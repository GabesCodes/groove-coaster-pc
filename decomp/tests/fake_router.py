"""A router that does not exist, on this computer only: answers the search and takes orders for ports as UPnP says. For tests."""
import http.server
import re
import socket
import threading

SERVICE = "urn:schemas-upnp-org:service:WANIPConnection:1"


class Router:
    """`address` is what it calls its own on the internet. `error` refuses ports, `permanent` knows no end for them, `taken` are ports
    of other computers, `elsewhere` lies about where its description is, `path` is the place for orders."""

    def __init__(self, address="203.0.113.5", error=0, permanent=False, taken=(), elsewhere=None, path="/ctl/IPConn", junk=False):
        """Starts it."""
        self.address, self.error, self.permanent, self.taken, self.elsewhere, self.path, self.junk = address, error, permanent, set(taken), elsewhere, path, junk
        self.open, self.names, self.orders, self.closed = {}, {}, [], False
        router = self

        class Desk(http.server.BaseHTTPRequestHandler):
            """Its web pages."""

            def log_message(self, *_):
                """Says nothing."""

            def answer(self, status, text):
                """Sends a page."""
                self.send_response(status)
                self.send_header("Content-Length", str(len(text)))
                self.end_headers()
                self.wfile.write(text.encode("latin1"))

            def do_GET(self):  # noqa: N802
                """The description."""
                if router.junk:
                    self.answer(200, "<service>" * 30000 + "<serviceType>" + "\xff" * 5000)
                    return
                self.answer(200, "<?xml version=\"1.0\"?><root><device><serviceList><service><serviceType>urn:schemas-upnp-org:service:Layer3Forwarding:1</serviceType>"
                                 "<controlURL>/wrong</controlURL></service></serviceList><deviceList><device><serviceList><service>"
                                 f"<serviceType>{SERVICE}</serviceType><controlURL>{router.path}</controlURL></service></serviceList></device></deviceList></device></root>")

            def do_POST(self):  # noqa: N802
                """An order."""
                body = self.rfile.read(int(self.headers["Content-Length"])).decode()
                what = self.headers["SOAPAction"].strip('"').split("#")
                values = dict(re.findall(r"<(New\w+)>([^<]*)</", body))
                router.orders.append((self.path, what[-1], values))
                error, more, port = 0, "", int(values.get("NewExternalPort", 0))
                if "/" + self.path.lstrip("/") != "/" + router.path.lstrip("/") or what[0] != SERVICE:
                    error = 401
                elif what[-1] == "GetExternalIPAddress":
                    more = f"<NewExternalIPAddress>{router.address}</NewExternalIPAddress>"
                elif what[-1] == "AddPortMapping":
                    error = router.error or (718 if port in router.taken else 725 if router.permanent and values["NewLeaseDuration"] != "0" else 0)
                    if not error:
                        router.names[port] = values["NewPortMappingDescription"]
                        router.open[port] = (values["NewInternalClient"], int(values["NewInternalPort"]), int(values["NewLeaseDuration"]))
                elif what[-1] == "GetSpecificPortMappingEntry":
                    if port in router.open:
                        more = f"<NewInternalClient>{router.open[port][0]}</NewInternalClient><NewPortMappingDescription>{router.names[port]}</NewPortMappingDescription>"
                    else:
                        error = 714
                elif what[-1] == "DeletePortMapping":
                    error = 0 if router.open.pop(port, None) else 714
                if error:
                    self.answer(500, f"<s:Fault><detail><UPnPError><errorCode>{error}</errorCode></UPnPError></detail></s:Fault>")
                else:
                    self.answer(200, f"<s:Envelope><s:Body><u:{what[-1]}Response>{more}</u:{what[-1]}Response></s:Body></s:Envelope>")
        self.desk = http.server.ThreadingHTTPServer(("127.0.0.1", 0), Desk)
        threading.Thread(target=self.desk.serve_forever, daemon=True).start()
        self.ear = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.ear.bind(("127.0.0.1", 0))
        self.ask = f"127.0.0.1:{self.ear.getsockname()[1]}"
        threading.Thread(target=self.listen, daemon=True).start()

    def listen(self):
        """Answers those who look for a router."""
        while not self.closed:
            try:
                data, who = self.ear.recvfrom(2048)
            except OSError:
                return
            if b"M-SEARCH" not in data or b"ssdp:discover" not in data:
                continue
            if self.junk:
                self.ear.sendto(bytes(range(256)) * 4, who)
            place = self.elsewhere or f"http://127.0.0.1:{self.desk.server_port}/desc.xml"
            self.ear.sendto(f"HTTP/1.1 200 OK\r\nCACHE-CONTROL: max-age=120\r\nST: urn:schemas-upnp-org:device:InternetGatewayDevice:1\r\nLocation: {place}\r\n\r\n".encode(), who)

    def close(self):
        """Ends it."""
        self.closed = True
        self.ear.close()
        self.desk.shutdown()
        self.desk.server_close()
