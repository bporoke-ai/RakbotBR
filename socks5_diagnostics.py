"""Passive diagnostics for the pinned PyRakBR SOCKS5 receiver."""
import socket
from urllib.parse import unquote, urlsplit


def redact(value, account_password=None, proxy=None):
    value = str(value or "")
    secrets = [account_password, proxy]
    if proxy:
        try:
            parsed = urlsplit(proxy)
            if parsed.password:
                secrets.extend((parsed.password, unquote(parsed.password)))
            if parsed.username:
                secrets.extend((parsed.username, unquote(parsed.username)))
        except ValueError:
            pass
    for secret in sorted({s for s in secrets if isinstance(s, str) and s}, key=len, reverse=True):
        value = value.replace(secret, "[скрыто]")
    return value


def observe_receive(transport_class, on_error):
    """Keep the pinned receiver's behavior while exposing non-transient errors.

    Each worker is a separate process. No routing, packet data or retries are changed.
    """
    def recv(self, buffer_size=4096):
        if self.udp_sock is None:
            return None
        try:
            data = self.udp_sock.recv(buffer_size + 512)
        except (socket.timeout, BlockingIOError):
            return None
        except OSError as exc:
            on_error(f"{type(exc).__name__} (errno={exc.errno})")
            return None
        return self._strip_udp_packet(data)
    transport_class.recv = recv
