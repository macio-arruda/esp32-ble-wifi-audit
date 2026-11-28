"""Painel web da placa: lê a serial pela ponte e serve o dashboard em http://localhost:8080.
Linhas JSON viram o estado dos sensores; as demais vão para o log."""
import collections, http.server, json, os, threading, time, urllib.parse
import serial

PONTE = os.environ.get("PONTE", "rfc2217://host.docker.internal:4000?ign_set_control")
BAUD = int(os.environ.get("BAUD", "115200"))
AQUI = os.path.dirname(os.path.abspath(__file__))

linhas = collections.deque(maxlen=500)   # (id, hora, texto)
estado = {"conectado": False, "erro": "", "proximo": 1, "sensores": None}
dispositivos = {}                        # BLE: endereço → última leitura
redes = {}                               # Wi-Fi: BSSID → última leitura
trava = threading.Lock()
porta = {"serial": None}                 # a conexão serial aberta, para mandar comandos à placa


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
            porta["serial"] = s
            estado.update(conectado=True, erro="")
            while True:
                l = s.readline()
                if not l:
                    continue
                texto = l.decode(errors="replace").rstrip()
                if texto.startswith("{"):          # linha JSON de sensores: guarda só a última
                    try:
                        dado = json.loads(texto.replace("nan", "null"))
                    except ValueError:
                        dado = None
                    if dado and "ble" in dado:     # um dispositivo BLE visto na varredura
                        b = dado["ble"]
                        with trava:
                            anterior = dispositivos.get(b["addr"], {})
                            b["primeiro"] = anterior.get("primeiro", time.time())
                            b["visto"] = time.time()
                            if not b.get("nome"):
                                b["nome"] = anterior.get("nome", "")
                            dispositivos[b["addr"]] = b
                        continue
                    if dado and "wifi" in dado:    # uma rede Wi-Fi vista na varredura
                        w = dado["wifi"]
                        with trava:
                            anterior = redes.get(w["bssid"], {})
                            w["primeiro"] = anterior.get("primeiro", time.time())
                            w["visto"] = time.time()
                            redes[w["bssid"]] = w
                        continue
                    if dado:
                        estado["sensores"] = dado
                        continue
                guardar(texto)
        except Exception as e:
            porta["serial"] = None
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

    def do_POST(self):
        caminho = urllib.parse.urlparse(self.path).path
        if caminho == "/modo":   # a página diz qual aba está aberta
            tam = int(self.headers.get("Content-Length", 0))
            modo = self.rfile.read(tam).decode(errors="replace").strip()[:16]
            s = porta["serial"]
            try:
                if s and modo in ("sensores", "ble", "wifi"):
                    s.write(("MODO:" + modo + "\n").encode())
            except Exception:
                pass
            self.responder(b"ok", "text/plain")
        elif caminho == "/contador":   # a página manda os números que mostra, para o OLED bater
            tam = int(self.headers.get("Content-Length", 0))
            corpo = self.rfile.read(tam).decode(errors="replace").strip()[:48]
            s = porta["serial"]
            try:
                if s and corpo.startswith("CONTA:"):
                    s.write((corpo + "\n").encode())
            except Exception:
                pass
            self.responder(b"ok", "text/plain")
        elif caminho == "/operacao":   # a página alterna o modo de operação (BLE <-> nuvem); a placa reinicia
            tam = int(self.headers.get("Content-Length", 0))
            op = self.rfile.read(tam).decode(errors="replace").strip()[:8]
            s = porta["serial"]
            try:
                if s and op in ("ble", "nuvem"):
                    s.write(("OP:" + op + "\n").encode())
            except Exception:
                pass
            self.responder(b"ok", "text/plain")
        else:
            self.responder(b"", "text/plain")

    def do_GET(self):
        url = urllib.parse.urlparse(self.path)
        if url.path == "/linhas":
            desde = int(urllib.parse.parse_qs(url.query).get("desde", ["0"])[0])
            with trava:
                novas = [l for l in linhas if l[0] > desde]
                agora = time.time()
                ble = [dict(d, ha=round(agora - d["visto"])) for d in dispositivos.values() if agora - d["visto"] < 120]
                wifi = [dict(w, ha=round(agora - w["visto"])) for w in redes.values() if agora - w["visto"] < 180]
            dados = {"conectado": estado["conectado"], "erro": estado["erro"], "sensores": estado["sensores"],
                     "ble": ble, "wifi": wifi, "linhas": novas}
            self.responder(json.dumps(dados).encode(), "application/json")
        elif url.path == "/config.js":   # Web API key do Firebase para o login; arquivo fora do Git
            arq = os.path.join(AQUI, "config.js")
            corpo = open(arq, "rb").read() if os.path.exists(arq) else b"window.CONFIG = {};"
            self.responder(corpo, "application/javascript; charset=utf-8")
        else:
            with open(os.path.join(AQUI, "index.html"), "rb") as f:
                self.responder(f.read(), "text/html; charset=utf-8")


if __name__ == "__main__":
    threading.Thread(target=ler_serial, daemon=True).start()
    print("painel em http://localhost:8080", flush=True)
    http.server.ThreadingHTTPServer(("0.0.0.0", 8080), Handler).serve_forever()
