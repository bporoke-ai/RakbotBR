import errno
import socket
import unittest
from socks5_diagnostics import observe_receive, redact


class FakeSocket:
    def __init__(self, result):
        self.result = result

    def recv(self, size):
        if isinstance(self.result, Exception):
            raise self.result
        return self.result


class DiagnosticsTests(unittest.TestCase):
    def test_receive(self):
        class Transport:
            def _strip_udp_packet(self, data):
                return data[10:]
        errors = []
        observe_receive(Transport, errors.append)
        transport = Transport()
        for result in (socket.timeout(), BlockingIOError()):
            transport.udp_sock = FakeSocket(result)
            self.assertIsNone(transport.recv())
        self.assertEqual(errors, [])
        transport.udp_sock = FakeSocket(ConnectionRefusedError(errno.ECONNREFUSED, 'test'))
        self.assertIsNone(transport.recv())
        self.assertEqual(errors, [f'ConnectionRefusedError (errno={errno.ECONNREFUSED})'])
        transport.udp_sock = FakeSocket(b'0'*10 + b'hello')
        self.assertEqual(transport.recv(), b'hello')

    def test_redact(self):
        url = 'socks5://example-user:p%40ss@localhost:1080'
        self.assertEqual(redact('secret example-user p@ss ' + url, 'secret', url), '[скрыто] [скрыто] [скрыто] [скрыто]')
        self.assertEqual(redact('hello', '', None), 'hello')


if __name__ == '__main__':
    unittest.main()
