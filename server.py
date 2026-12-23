#!/usr/bin/env python3
"""server.py: face legătura dintre pagina din web/ și programul C.

Pornește cu `make web` și merge doar pe laptopul ăsta. Are două treburi:
  1. dă browserului fișierele din web/;
  2. când adaugi sau ștergi ceva din pagină (o materie, o lecție), pornește
     programul C, care verifică și salvează.
Cheia API rămâne în .env: o citește doar programul C, nu ajunge în pagină.
"""
import json
import os
import re
import socket
import subprocess
import sys
import tempfile
import threading
import webbrowser
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer

PORT = int(sys.argv[1]) if len(sys.argv) > 1 else 8421
ADRESE = (f"localhost:{PORT}", f"127.0.0.1:{PORT}")
MAX_CERERE = 2 * 1024 * 1024        # octeți

# Ce face programul C acum. Pagina întreabă în fiecare secundă.
stare = {"lucreaza": False, "pas": 0, "mesaj": "", "materie": "", "titlu": "", "eroare": ""}
zavor = threading.Lock()            # o singură schimbare odată


def ruleaza(comanda, *cuvinte, text=None):
    """Rulează ./recall și urmărește ce scrie. Întoarce eroarea sau "".

    `text` ajunge la program printr-un fișier temporar, dat ca ultim argument.
    """
    eroare = "programul C s-a oprit pe neasteptate"
    cale = None
    try:
        argumente = ["./recall", comanda, *cuvinte]
        if text is not None:
            with tempfile.NamedTemporaryFile("w", encoding="utf-8", delete=False) as f:
                cale = f.name
                f.write(text)
            argumente.append(cale)
        program = subprocess.Popen(argumente, stdout=subprocess.PIPE,
                                   encoding="utf-8", errors="replace")
        for rand in program.stdout:
            print(rand, end="", flush=True)             # se vede și în Terminal
            gata = re.search(r"\[(\d)/\d\].* gata", rand)
            if gata:
                stare.update(pas=int(gata.group(1)), mesaj="")
            elif rand.startswith("    "):               # „e aglomerat, încerc din nou”
                stare["mesaj"] = rand.strip()
            elif rand.startswith("Eroare: "):
                eroare = rand[len("Eroare: "):].strip()
        if program.wait() == 0:
            eroare = ""
    except (OSError, ValueError) as e:
        eroare = str(e)
    finally:
        if cale:
            os.unlink(cale)
    return eroare


def fa_lectia(materie, titlu, text):
    """Lecția cu AI durează, deci merge în fundal; pagina întreabă de `stare`."""
    eroare = ruleaza("--lectie-ai", materie, titlu, text=text)
    stare.update(lucreaza=False, eroare=eroare)


# Ce poate cere pagina: adresa și câmpurile pe care le trimite.
CERERI = {
    "/api/lectie": ("materie", "titlu", "text"),        # lecție făcută de AI
    "/api/raspuns": ("materie", "titlu", "json"),       # lecție gata făcută, lipită în pagină
    "/api/materie": ("nume",),                          # materie nouă, goală
    "/api/sterge-lectia": ("materie", "lectie"),
    "/api/sterge-materia": ("materie",),
}


class Pagina(SimpleHTTPRequestHandler):
    def __init__(self, *args, **kwargs):
        super().__init__(*args, directory="web", **kwargs)

    def end_headers(self):
        self.send_header("Cache-Control", "no-store")   # mereu versiunea nouă
        super().end_headers()

    def log_message(self, *args):
        pass                                            # Terminalul rămâne citeț

    def raspunde(self, cod, obiect):
        corp = json.dumps(obiect).encode()
        self.send_response(cod)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(corp)))
        self.end_headers()
        self.wfile.write(corp)

    def do_GET(self):
        if self.path == "/api/stare":
            self.raspunde(200, stare)
        else:
            super().do_GET()

    def do_POST(self):
        # Doar pagina noastră are voie: alt site deschis în browser ar putea
        # încerca și el să trimită cereri la localhost.
        gazda = self.headers.get("Host", "")
        if gazda not in ADRESE or self.headers.get("Origin") != "http://" + gazda:
            return self.raspunde(403, {"eroare": "cerere refuzata"})
        if self.path not in CERERI:
            return self.raspunde(404, {"eroare": "adresa necunoscuta"})
        try:
            lungime = int(self.headers.get("Content-Length", 0))
            if lungime > MAX_CERERE:
                return self.raspunde(413, {"eroare": "textul e prea lung"})
            cerere = json.loads(self.rfile.read(lungime))
            campuri = [cerere[c].strip() for c in CERERI[self.path]]
        except (ValueError, KeyError, TypeError, AttributeError):
            return self.raspunde(400, {"eroare": "cererea nu e completa"})

        with zavor:
            if stare["lucreaza"]:
                return self.raspunde(409, {"eroare": "AI-ul face deja o lectie; asteapta sa termine"})
            if self.path == "/api/lectie":
                stare.update(lucreaza=True, pas=0, mesaj="", materie=campuri[0],
                             titlu=campuri[1], eroare="")
                threading.Thread(target=fa_lectia, args=campuri, daemon=True).start()
                return self.raspunde(202, stare)
            if self.path == "/api/raspuns":
                eroare = ruleaza("--lectie-json", *campuri[:2], text=campuri[2])
            elif self.path == "/api/materie":
                eroare = ruleaza("--materie-noua", *campuri)
            else:                                       # /api/sterge-... -> --sterge-...
                eroare = ruleaza("--" + self.path[len("/api/"):], *campuri)
        self.raspunde(422 if eroare else 200, {"eroare": eroare})


def port_ocupat():
    try:
        socket.create_connection(("localhost", PORT), timeout=1).close()
        return True
    except OSError:
        return False


if __name__ == "__main__":
    if port_ocupat():
        sys.exit(f"Portul {PORT} e ocupat. Daca Recall e pornit in alt Terminal, opreste-l acolo cu "
                 f"Ctrl+C.\nDaca e alt program, incearca: make web PORT={PORT + 1}")
    server = ThreadingHTTPServer(("127.0.0.1", PORT), Pagina)
    print(f"Pagina e la http://localhost:{PORT} (oprire: Ctrl+C)", flush=True)
    webbrowser.open(f"http://localhost:{PORT}")
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        print("\nLa revedere!")
