#!/usr/bin/env python3
"""Servidor HTTP local do visualizador 3D (web/) do phase-field-sim.

Substitui `python -m http.server` por tres motivos praticos no Windows:
  * MIME fixo: o http.server le os tipos do Registro do Windows, que em varias
    maquinas mapeia .js para text/plain -> o navegador recusa o modulo ES
    (web/trails-csv.js) e a pagina fica em branco;
  * Cache-Control: no-store, para o botao "Recarregar" sempre ver o CSV novo;
  * sem SO_REUSEADDR no Windows (la ele permite dois servidores na MESMA porta).

Tambem identifica a si mesmo em /__pfs__ para reaproveitar um servidor que ja
serve este projeto e abre o navegador padrao (os.startfile via `webbrowser`).

Uso:
    python scripts/serve.py [--port 8000] [--csv trails.csv] [--no-browser]
"""
from __future__ import annotations

import argparse
import json
import os
import signal
import subprocess
import sys
import urllib.parse
import urllib.request
import webbrowser
from functools import partial
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

APP_ID = "phase-field-sim"
ROOT = Path(__file__).resolve().parent.parent

MIME_TYPES = {
    ".html": "text/html; charset=utf-8",
    ".js": "text/javascript; charset=utf-8",
    ".mjs": "text/javascript; charset=utf-8",
    ".css": "text/css; charset=utf-8",
    ".json": "application/json",
    ".csv": "text/csv; charset=utf-8",
    ".png": "image/png",
    ".svg": "image/svg+xml",
    ".ico": "image/x-icon",
}


def same_path(a: str | os.PathLike, b: str | os.PathLike) -> bool:
    return os.path.normcase(os.path.realpath(a)) == os.path.normcase(os.path.realpath(b))


class Handler(SimpleHTTPRequestHandler):
    verbose = False

    def guess_type(self, path):  # noqa: D401 - API do http.server
        return MIME_TYPES.get(Path(str(path)).suffix.lower()) or super().guess_type(path)

    def end_headers(self):
        self.send_header("Cache-Control", "no-store")
        super().end_headers()

    def do_GET(self):
        if self.path.split("?", 1)[0] == "/__pfs__":
            body = json.dumps({"app": APP_ID, "root": str(ROOT)}).encode()
            self.send_response(200)
            self.send_header("Content-Type", "application/json")
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)
            return
        super().do_GET()

    def handle(self):
        # Navegadores fecham conexoes keep-alive sem aviso; no Windows isso vira
        # ConnectionResetError/ConnectionAbortedError: ruido, nao erro.
        try:
            super().handle()
        except (ConnectionResetError, ConnectionAbortedError, BrokenPipeError):
            pass

    def log_message(self, fmt, *args):
        if self.verbose:
            super().log_message(fmt, *args)


class Server(ThreadingHTTPServer):
    daemon_threads = True
    allow_reuse_address = os.name != "nt"


def probe(port: int) -> dict | None:
    """Retorna a identificacao do servidor na porta, se for um servidor do pfs."""
    try:
        with urllib.request.urlopen(f"http://127.0.0.1:{port}/__pfs__", timeout=0.6) as r:
            data = json.loads(r.read().decode())
            return data if data.get("app") == APP_ID else None
    except Exception:
        return None


def open_browser(url: str) -> bool:
    # Python do MSYS (/usr/bin/python) nao e nativo: usa o 'start' do cmd.
    if os.name != "nt" and (sys.platform == "cygwin" or os.environ.get("MSYSTEM")):
        env = dict(os.environ, MSYS2_ARG_CONV_EXCL="*")
        return subprocess.run(["cmd", "/c", "start", "", url], env=env).returncode == 0
    try:
        return webbrowser.open(url)
    except Exception:
        return False


def csv_query(csv: str) -> str:
    """Caminho do CSV relativo a raiz, para o parametro ?csv= da pagina."""
    p = Path(csv)
    if not p.is_absolute():
        p = ROOT / p
    try:
        rel = p.resolve().relative_to(ROOT).as_posix()
    except ValueError:
        print(f"[serve] aviso: {csv} esta fora de {ROOT}; o servidor nao consegue entrega-lo.\n"
              f"        Use 'Abrir...' na pagina ou gere o CSV dentro do projeto.", file=sys.stderr)
        return ""
    if not (ROOT / rel).is_file():
        print(f"[serve] aviso: {rel} nao existe (ainda).", file=sys.stderr)
    return "" if rel == "trails.csv" else "?csv=" + urllib.parse.quote(rel)


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--port", type=int, default=int(os.environ.get("PFS_PORT", 8000)))
    ap.add_argument("--host", default="127.0.0.1")
    ap.add_argument("--csv", default="trails.csv", help="CSV a exibir (relativo a raiz do projeto)")
    ap.add_argument("--no-browser", action="store_true", help="nao abre o navegador")
    ap.add_argument("--tries", type=int, default=20, help="portas a tentar a partir de --port")
    ap.add_argument("--verbose", action="store_true", help="registra cada requisicao")
    args = ap.parse_args()

    if not (ROOT / "web" / "index.html").is_file():
        print(f"[serve] erro: {ROOT / 'web' / 'index.html'} nao encontrado", file=sys.stderr)
        return 1

    query = csv_query(args.csv)
    Handler.verbose = args.verbose
    handler = partial(Handler, directory=str(ROOT))

    server = None
    port = args.port
    for port in range(args.port, args.port + max(1, args.tries)):
        ident = probe(port)
        if ident is not None:
            if same_path(ident.get("root", ""), ROOT):
                url = f"http://localhost:{port}/web/{query}"
                print(f"[serve] servidor ja ativo para este projeto: {url}")
                if not args.no_browser and not open_browser(url):
                    print(f"[serve] abra manualmente: {url}")
                return 0
            continue  # outro projeto pfs nesta porta
        try:
            server = Server((args.host, port), handler)
            break
        except OSError:
            print(f"[serve] porta {port} ocupada; tentando {port + 1}", file=sys.stderr)
    if server is None:
        print("[serve] erro: nenhuma porta livre encontrada", file=sys.stderr)
        return 1

    url = f"http://localhost:{port}/web/{query}"
    print(f"[serve] servindo {ROOT} em http://{args.host}:{port}/")
    print(f"[serve] visualizador: {url}")
    if not args.no_browser and not open_browser(url):
        print(f"[serve] nao foi possivel abrir o navegador; abra manualmente: {url}")
    print("[serve] Ctrl+C para encerrar", flush=True)

    # Shells sem controle de jobs (e alguns executores de tasks) iniciam processos com
    # SIGINT ignorado; restaura o Ctrl+C e trata SIGTERM como encerramento normal.
    signal.signal(signal.SIGINT, signal.default_int_handler)
    if hasattr(signal, "SIGTERM"):
        signal.signal(signal.SIGTERM, lambda *_: (_ for _ in ()).throw(KeyboardInterrupt()))
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        server.server_close()
        print("\n[serve] encerrado")
    return 0


if __name__ == "__main__":
    sys.exit(main())
