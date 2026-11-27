"""Painel web da serial: lê a placa pela ponte e mostra as linhas em http://localhost:8080."""
import collections, http.server, json, os, threading, time, urllib.parse
import serial

PONTE = os.environ.get("PONTE", "rfc2217://host.docker.internal:4000?ign_set_control")
BAUD = int(os.environ.get("BAUD", "115200"))
AQUI = os.path.dirname(os.path.abspath(__file__))

linhas = collections.deque(maxlen=500)   # (id, hora, texto)
estado = {"conectado": False, "erro": "", "proximo": 1}
trava = threading.Lock()


def guardar(texto):
    with trava:
        linhas.append((estado["proximo"], time.strftime("%H:%M:%S"), texto))
        estado["proximo"] += 1


def ler_serial():
    while True:
        try:
            s = serial.serial_for_url(PONTE, BAUD, timeout=1, do_not_open=True)
            s.dtr = False   # DTR/RTS ligados seguram o ESP32 em reset
            s.rts = False
            s.open()
            estado.update(conectado=True, erro="")
            while True:
                l = s.readline()
                if l:
                    guardar(l.decode(errors="replace").rstrip())
        except Exception as e:
            estado.update(conectado=False, erro=str(e))
            time.sleep(2)


class Handler(http.server.BaseHTTPRequestHandler):
    def log_message(self, *a):
        pass

    def responder(self, corpo, tipo):
        self.send_response(200)
        self.send_header("Content-Type", tipo)
        self.end_headers()
        self.wfile.write(corpo)

    def do_GET(self):
        url = urllib.parse.urlparse(self.path)
        if url.path == "/linhas":
            desde = int(urllib.parse.parse_qs(url.query).get("desde", ["0"])[0])
            with trava:
                novas = [l for l in linhas if l[0] > desde]
            dados = {"conectado": estado["conectado"], "erro": estado["erro"], "linhas": novas}
            self.responder(json.dumps(dados).encode(), "application/json")
        else:
            with open(os.path.join(AQUI, "index.html"), "rb") as f:
                self.responder(f.read(), "text/html; charset=utf-8")


if __name__ == "__main__":
    threading.Thread(target=ler_serial, daemon=True).start()
    print("painel em http://localhost:8080", flush=True)
    http.server.ThreadingHTTPServer(("0.0.0.0", 8080), Handler).serve_forever()
