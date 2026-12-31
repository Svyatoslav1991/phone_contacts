"""Закройте оба экземпляра. Запуск из корня проекта
    python tests/test_reconnect.py <путь-к-phone_contacts.exe>
Проверяет только временные копии приложения. Требуется Python 3.9+ и Qt в PATH.
"""
import json
import os
import shutil
import socket
import sqlite3
import struct
import subprocess
import sys
import tempfile
import time
import uuid
from contextlib import closing, contextmanager
from pathlib import Path

HOST = "127.0.0.1"
PORT = 45454
PHONE = "+8-999-111-22-33"
WRITER = "11111111-1111-4111-8111-111111111111"
OTHER = "eeeeeeee-eeee-4eee-8eee-eeeeeeeeeeee"
HELLO = dict(v=2, type="hello", app="phone_contacts")
OFFER = dict(v=2, type="ping", sync=1)


def require(ok, message):
    if not ok:
        raise AssertionError(message)


def key(n):
    return str(uuid.UUID(int=n))


def record(n, stamp, name, writer=WRITER):
    return (key(n), writer, stamp, int(name is None), name, PHONE if name else None, 8)


def visible(rows):
    return sorted((r[4], r[5], r[6], r[2]) for r in rows if not r[3])


def seed(path, rows):
    # Вызывается только для остановленного тестового экземпляра.
    with closing(sqlite3.connect(path)) as db, db:
        db.execute("CREATE TABLE IF NOT EXISTS contacts(name TEXT PRIMARY KEY NOT NULL,"
                   "phone TEXT NOT NULL,country INTEGER NOT NULL,timestamp INTEGER NOT NULL)")
        db.execute("CREATE TABLE IF NOT EXISTS contact_versions(id TEXT PRIMARY KEY NOT NULL,"
                   "writer TEXT NOT NULL,stamp INTEGER NOT NULL,deleted INTEGER NOT NULL,"
                   "name TEXT,phone TEXT,country INTEGER)")
        db.execute("DELETE FROM contacts")
        db.execute("DELETE FROM contact_versions")
        db.executemany("INSERT INTO contact_versions VALUES (?,?,?,?,?,?,?)", rows)
        db.executemany("INSERT INTO contacts VALUES (?,?,?,?)", visible(rows))


def state(path):
    with closing(sqlite3.connect(path)) as db:
        db.execute("BEGIN")
        versions = db.execute("SELECT id,writer,stamp,deleted,NULLIF(name,''),NULLIF(phone,''),"
                              "country FROM contact_versions ORDER BY id").fetchall()
        contacts = db.execute("SELECT name,phone,country,timestamp FROM contacts ORDER BY name").fetchall()
        return versions, contacts


def wait_equal(paths, rows, processes):
    goal = (sorted(rows), visible(rows))
    deadline = time.monotonic() + 25
    while time.monotonic() < deadline:
        for p in processes:
            require(p.poll() is None, f"Приложение завершилось с кодом {p.returncode}")
        if all(state(path) == goal for path in paths):
            return
        time.sleep(0.1)
    raise AssertionError(f"Базы не сошлись. Ожидалось {len(rows)} версий, получено "
                         f"{[len(state(path)[0]) for path in paths]}")


@contextmanager
def launch(exe):
    env = dict(os.environ, QT_QPA_PLATFORM="offscreen", QT_QUICK_BACKEND="software")
    p = subprocess.Popen([str(exe)], cwd=exe.parent, env=env)
    try:
        yield p
    finally:
        if p.poll() is None:
            p.terminate()
            p.wait(timeout=8)


def frame(obj):
    data = json.dumps(obj, ensure_ascii=False).encode()
    return struct.pack("!I", len(data)) + data


def send(sock, kind, **data):
    sock.sendall(frame(dict(v=2, type=kind, **data)))


def read(sock, n):
    result = bytearray()
    while len(result) < n:
        chunk = sock.recv(n - len(result))
        if not chunk:
            raise EOFError("Соединение закрыто")
        result.extend(chunk)
    return result


def receive(sock):
    size, = struct.unpack("!I", read(sock, 4))
    require(0 < size <= 65536, "Размер пакета")
    return json.loads(read(sock, size))


def connect_when_ready(process):
    # До listen() Windows может вернуть как отказ, так и тайм-аут первой попытки.
    # После подключения тайм-ауты чтения уже означают ошибку протокола.
    deadline = time.monotonic() + 12
    while True:
        code = process.poll()
        require(code is None, f"Приложение завершилось с кодом {code}")
        remaining = deadline - time.monotonic()
        if remaining <= 0:
            raise TimeoutError(f"Приложение не открыло {HOST}:{PORT} за 12 с")
        try:
            return socket.create_connection((HOST, PORT), timeout=min(2, remaining))
        except (ConnectionRefusedError, TimeoutError, socket.timeout):
            time.sleep(max(0, min(0.1, deadline - time.monotonic())))


@contextmanager
def peer(process):
    with connect_when_ready(process) as sock:
        sock.settimeout(6)
        require(receive(sock) == HELLO, "Неверный hello")
        sock.sendall(frame(HELLO))
        require(receive(sock) == OFFER, "Обновите исполняемый файл")
        sock.sendall(frame(OFFER))
        packets = []
        while True:
            p = receive(sock)
            if p["type"] == "sync_end":
                break
            if p["type"] != "ping":
                packets.append(p)
        require(packets and packets[0]["type"] == "sync_begin", "Нет начала снимка")
        send(sock, "sync_ack")
        yield sock, packets[1:]


def mock_tests(process, db):
    def send_rows(sock):
        send(sock, "sync_begin")
        for n, name in [(1, "Анна"), (2, "Борис")]:
            send(sock, "upsert", id=key(n), writer=WRITER,
                 Person=dict(name=name, phone=PHONE, country=8, timestamp=10))

    with peer(process) as (sock, snapshot):
        require(not snapshot, "Первый снимок должен быть пустым")
        send_rows(sock)
        # Ожидаем следующий ping, чтобы процесс успел разобрать кадры до разрыва.
        require(receive(sock)["type"] == "ping", "Раннее подтверждение")
        require(state(db) == ([], []), "Получен незавершённый снимок")
    time.sleep(0.25)
    with closing(sqlite3.connect(db)) as conn, conn:
        conn.execute("CREATE TRIGGER fail_insert BEFORE INSERT ON contacts "
                     "WHEN NEW.name='Борис' BEGIN SELECT RAISE(ABORT,'test rollback'); END")
    with peer(process) as (sock, snapshot):
        require(not snapshot, "Обрыв оставил частичные изменения")
        print("PASS interrupted snapshot")
        send_rows(sock)
        send(sock, "sync_end")
        try:
            while receive(sock)["type"] == "ping":
                pass
        except (EOFError, ConnectionResetError, ConnectionAbortedError):
            pass
        else:
            raise AssertionError("После отказа SQLite ожидался разрыв без ACK")
    require(state(db) == ([], []), "Ошибочная транзакция не откатилась")
    with closing(sqlite3.connect(db)) as conn, conn:
        conn.execute("DROP TRIGGER fail_insert")
    print("PASS rollback without ACK")
    with peer(process) as (sock, snapshot):
        require(not snapshot, "После отката остались версии")
        send_rows(sock)
        send(sock, "sync_end")
        reply = receive(sock)
        while reply["type"] == "ping":
            reply = receive(sock)
        require(reply["type"] == "sync_ack", "Нет подтверждения записи")
        expected = [record(1, 10, "Анна"), record(2, 10, "Борис")]
        require(state(db) == (expected, visible(expected)), "ACK до записи в SQLite")
    print("PASS retry and ACK")


def run(original, root):
    for port in (PORT, PORT + 1):
        with socket.socket() as probe:
            if hasattr(socket, "SO_EXCLUSIVEADDRUSE"):
                probe.setsockopt(socket.SOL_SOCKET, socket.SO_EXCLUSIVEADDRUSE, 1)
            else:
                probe.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
            probe.bind((HOST, port))

    a, b = (root / d / original.name for d in ("A", "B"))
    for exe in (a, b):
        exe.parent.mkdir()
        shutil.copy2(original, exe)
    da, db = [p.parent / "contacts.sqlite" for p in (a, b)]
    seed(da, [])
    first = [record(1, 9, "Старая версия"), record(2, 10, None, OTHER),
             record(3, 12, "Вера", OTHER), record(4, 14, "Глеб", OTHER)]
    seed(db, first)
    with launch(a) as left:
        mock_tests(left, da)
        expected = [record(1, 10, "Анна")] + first[1:]
        with launch(b) as right:
            wait_equal([da, db], expected, [left, right])
            print("PASS two apps and deletion on tie")

        # Имитируем автономную работу B. Пропускаем обновления A в копии B.
        extra = [record(i, 100, f"Контакт-{i:05d}") for i in range(10, 6010)]
        offline = [record(1, 22, "Анна новая", OTHER), record(2, 9, "Борис"),
                   record(3, 13, None, OTHER)] + extra
        seed(db, offline)
        expected = [offline[0], first[1], offline[2], first[3]] + extra
        with launch(b) as right:
            wait_equal([da, db], expected, [left, right])
            print("PASS restart, offline edits and 6000 extra contacts")

        # Маркер доказывает, что прошёл ещё один обмен с теми же версиями.
        expected.append(record(7, 201, "Маркер", OTHER))
        seed(db, expected)
        with launch(b) as right:
            wait_equal([da, db], expected, [left, right])
            print("PASS repeat without duplicates")

            # B продолжает работать и сам подключается к вернувшемуся A.
            left.terminate()
            left.wait(timeout=8)
            latest = record(7, 202, "После разрыва", WRITER)
            seed(da, [latest])
            expected[-1] = latest
            with launch(a) as restarted:
                wait_equal([da, db], expected, [restarted, right])
                print("PASS automatic reconnect without restarting B")


if __name__ == "__main__":
    if len(sys.argv) != 2 or not Path(sys.argv[1]).is_file():
        raise SystemExit("python tests/test_reconnect.py <path-to-phone_contacts.exe>")
    with tempfile.TemporaryDirectory(prefix="phone_contacts_sync_") as folder:
        run(Path(sys.argv[1]).resolve(), Path(folder))
