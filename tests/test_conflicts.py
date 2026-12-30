"""Python 3.9+. Закройте оба экземпляра и передайте путь к новому phone_contacts.exe.
Тест подключает временную копию программы к тестовому серверу на 127.0.0.1.
Каждый запуск проходит в новой папке. Рабочая contacts.sqlite не используется.
"""
import os
import sys
import time
import json
import uuid
import shutil
import socket
import struct
import sqlite3
import tempfile
import subprocess
from pathlib import Path
from contextlib import contextmanager

ID = "b8b3d53d-c134-43ff-a82c-72d75c1fa2dc"
LOW = "11111111-1111-4111-8111-111111111111"
HIGH = "eeeeeeee-eeee-4eee-8eee-eeeeeeeeeeee"
PHONE = "+8-999-111-22-33"
HELLO = dict(v=2, type="hello", app="phone_contacts")


def encode(obj):
    body = json.dumps(obj, ensure_ascii=False).encode("utf-8")
    return struct.pack("!I", len(body)) + body


def read_exact(sock, size):
    buf = bytearray()
    while len(buf) < size:
        part = sock.recv(size - len(buf))
        if not part:
            raise RuntimeError("Соединение закрыто")
        buf.extend(part)
    return bytes(buf)


def upsert(stamp, name, writer=LOW, key=ID):
    return dict(v=2, type="upsert", id=key, writer=writer,
                Person=dict(name=name, phone=PHONE, country=8, timestamp=stamp))


def remove(stamp):
    return dict(v=2, type="remove", id=ID, writer=LOW, timestamp=stamp)


@contextmanager
def app(server, exe):
    env = dict(os.environ, QT_QPA_PLATFORM="offscreen", QT_QUICK_BACKEND="software")
    process = subprocess.Popen([str(exe)], cwd=exe.parent, env=env)
    try:
        sock, _ = server.accept()
        try:
            sock.settimeout(5)
            size, = struct.unpack("!I", read_exact(sock, 4))
            if size > 65536 or json.loads(read_exact(sock, size)) != HELLO:
                raise RuntimeError("Нужна сборка с версией протокола 2")
            sock.sendall(encode(HELLO))
            yield sock
        finally:
            if process.poll() is None:
                process.terminate()
                process.wait(timeout=5)
            sock.close()
    finally:
        if process.poll() is None:
            process.terminate()
            process.wait(timeout=5)


def check(db, sock, packets, expected, version):
    # Контрольная запись гарантирует, что обработаны все предыдущие пакеты.
    marker = str(uuid.uuid4())
    packets = list(packets) + [upsert(1, "test-" + marker, LOW, marker)]
    sock.sendall(b"".join(map(encode, packets)))
    deadline = time.monotonic() + 4
    while time.monotonic() < deadline:
        if db.execute("SELECT 1 FROM contact_versions WHERE id=?", (marker,)).fetchone():
            break
        time.sleep(0.03)
    else:
        raise RuntimeError("Таймаут обработки пакетов")
    rows = db.execute("SELECT name, timestamp FROM contacts WHERE name NOT LIKE 'test-%' ORDER BY name").fetchall()
    actual = db.execute("SELECT stamp,deleted,writer FROM contact_versions WHERE id=?", (ID,)).fetchone()
    if (rows, actual) != (expected, version):
        raise AssertionError((rows, actual, expected, version))


def run(server, original, reverse):
    with tempfile.TemporaryDirectory(prefix="phone_contacts_test_") as tmp:
        exe = Path(shutil.copy2(original, tmp))
        db = sqlite3.connect(str(exe.parent / "contacts.sqlite"), isolation_level=None)
        try:
            db.execute("CREATE TABLE contacts(name TEXT PRIMARY KEY NOT NULL,phone TEXT NOT NULL,"
                       "country INTEGER NOT NULL,timestamp INTEGER NOT NULL)")
            db.execute("INSERT INTO contacts VALUES(?,?,8,1)", ("Старая запись", PHONE))
            base = [("Старая запись", 1)]
            def pair(a, b):
                return [b, a] if reverse else [a, b]

            with app(server, exe) as sock:
                check(db, sock, pair(upsert(10, "Борис", HIGH), upsert(11, "Анна")),
                      [("Анна", 11)] + base, (11, 0, LOW))
                check(db, sock, pair(upsert(12, "Иван"), upsert(12, "Ирина", HIGH)),
                      [("Ирина", 12)] + base, (12, 0, HIGH))
                check(db, sock, pair(upsert(13, "Игорь", HIGH), remove(13)), base, (13, 1, LOW))
            with app(server, exe) as sock:
                check(db, sock, [remove(13), upsert(12, "Ирина", HIGH)], base, (13, 1, LOW))
                check(db, sock, [upsert(14, "Анна"), remove(13), upsert(14, "Анна")],
                      [("Анна", 14)] + base, (14, 0, LOW))
        finally:
            db.close()


if __name__ == "__main__":
    if len(sys.argv) != 2 or not Path(sys.argv[1]).is_file():
        raise SystemExit("python test_conflicts.py <path-to-phone_contacts.exe>")
    with socket.socket() as server:
        if hasattr(socket, "SO_EXCLUSIVEADDRUSE"):
            server.setsockopt(socket.SOL_SOCKET, socket.SO_EXCLUSIVEADDRUSE, 1)
        else:
            server.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        server.bind(("127.0.0.1", 45454))
        server.listen(1)
        server.settimeout(8)
        for reverse in [False, True]:
            run(server, Path(sys.argv[1]).resolve(), reverse)
            print("PASS", "reverse" if reverse else "forward")
