#!/usr/bin/env python3
# A server for the sign-in dialog: /basic and /digest ask for user "andy", password "secret". Run
# `python3 serve.py [port]` on a Mac on the console's network and open http://<the Mac>:8080/basic.
# Every wrong pair gets a new challenge, so the dialog comes back up.

import base64
import hashlib
import os
import sys
from http.server import BaseHTTPRequestHandler, HTTPServer

USER = "andy"
PASSWORD = "secret"
REALM = "Biscotti Web test"
NONCE = os.urandom(8).hex()


def md5(text):
    return hashlib.md5(text.encode()).hexdigest()


def digest_ok(header, method):
    fields = {}
    for part in header[len("Digest "):].split(","):
        if "=" in part:
            key, value = part.strip().split("=", 1)
            fields[key] = value.strip('"')
    if fields.get("username") != USER or fields.get("nonce") != NONCE:
        return False
    ha1 = md5(f"{USER}:{REALM}:{PASSWORD}")
    ha2 = md5(f"{method}:{fields.get('uri', '')}")
    if fields.get("qop") == "auth":
        want = md5(f"{ha1}:{NONCE}:{fields.get('nc', '')}:{fields.get('cnonce', '')}:auth:{ha2}")
    else:
        want = md5(f"{ha1}:{NONCE}:{ha2}")
    return fields.get("response") == want


class Handler(BaseHTTPRequestHandler):
    def do_GET(self):
        path = self.path.split("?")[0]
        header = self.headers.get("Authorization", "")
        if path == "/basic":
            ok = header == "Basic " + base64.b64encode(f"{USER}:{PASSWORD}".encode()).decode()
            challenge = f'Basic realm="{REALM}"'
        elif path == "/digest":
            ok = header.startswith("Digest ") and digest_ok(header, "GET")
            challenge = f'Digest realm="{REALM}", qop="auth", nonce="{NONCE}", algorithm=MD5'
        else:
            body = b"<p><a href=/basic>basic</a> <a href=/digest>digest</a>"
            self.send_response(200)
            self.send_header("Content-Type", "text/html")
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)
            return
        if ok:
            body = f"<h1>{path[1:]} sign-in worked</h1>".encode()
            self.send_response(200)
            self.send_header("Content-Type", "text/html")
        else:
            body = b"<h1>sign-in needed</h1>"
            self.send_response(401)
            self.send_header("WWW-Authenticate", challenge)
            self.send_header("Content-Type", "text/html")
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)


if __name__ == "__main__":
    HTTPServer(("", int(sys.argv[1]) if len(sys.argv) > 1 else 8080), Handler).serve_forever()
