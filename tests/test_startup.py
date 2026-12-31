"""Проверки запуска TCP-сервера без ожидания реальных тайм-аутов."""
import unittest
from unittest.mock import Mock, patch

from test_reconnect import connect_when_ready


class StartupTest(unittest.TestCase):
    @patch("test_reconnect.time.sleep")
    @patch("test_reconnect.socket.create_connection")
    def test_retries_only_during_startup(self, connect, sleep):
        process = Mock()
        process.poll.return_value = None
        peer = object()
        connect.side_effect = [TimeoutError(), ConnectionRefusedError(), peer]
        self.assertIs(connect_when_ready(process), peer)
        self.assertEqual(sleep.call_count, 2)

    @patch("test_reconnect.time.monotonic", side_effect=[0, 0, 12, 12])
    @patch("test_reconnect.socket.create_connection", side_effect=TimeoutError())
    def test_deadline(self, connect, clock):
        process = Mock()
        process.poll.return_value = None
        with self.assertRaisesRegex(TimeoutError, "45454"):
            connect_when_ready(process)
        connect.assert_called_once()

    def test_early_exit(self):
        process = Mock()
        process.poll.return_value = 7
        with self.assertRaisesRegex(AssertionError, "кодом 7"):
            connect_when_ready(process)


if __name__ == "__main__":
    unittest.main()
