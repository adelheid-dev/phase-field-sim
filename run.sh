#!/usr/bin/env bash

# run.sh - fluxo completo com um comando:
#   1. compila o simulador se algo mudou      (scripts/build.sh, via CMakePresets)
#   2. roda a simulacao e valida o trails.csv (argumentos repassados ao .exe)
#   3. sobe o servidor local e abre o navegador (scripts/serve.py)
#
#   ./run.sh
#   ./run.sh --particles 800 --steps 2500
#   ./run.sh --trail 400 --out dados/trails.csv
#   ./run.sh --help                            # ajuda do simulador
#
# Variaveis de ambiente (opcionais):
#   PFS_PRESET=mingw-release   configure preset (padrao: mingw-release no Windows)
#   PFS_PORT=8000              porta do servidor HTTP
#   PFS_SKIP_BUILD=1           nao recompila
#   PFS_NO_BROWSER=1           nao abre o navegador
#   PFS_NO_SERVER=1            so compila e roda a simulacao

set -euo pipefail
# shellcheck source=scripts/common.sh
source "$(dirname "${BASH_SOURCE[0]}")/scripts/common.sh"
cd "$PFS_ROOT"

# --- argumentos do simulador: --help e --out -----------------------------------
CSV_OUT="trails.csv"
WANT_HELP=0
args=("$@")
for ((i = 0; i < ${#args[@]}; i++)); do
    case "${args[i]}" in
        -h|--help) WANT_HELP=1 ;;
        --out)
            (( i + 1 < ${#args[@]} )) || pfs_die "--out precisa de um valor"
            CSV_OUT="${args[i + 1]}" ;;
    esac
done

# --- 1. compilacao ----
if [[ "${PFS_SKIP_BUILD:-0}" != "1" ]]; then
    bash "$PFS_ROOT/scripts/build.sh" --preset "$PFS_PRESET" --target phase_field_sim
fi

BUILD_DIR="$(pfs_preset_binary_dir "$PFS_PRESET")" || exit 1
EXE="$BUILD_DIR/bin/phase_field_sim.exe"
[[ -f "$EXE" ]] || EXE="$BUILD_DIR/bin/phase_field_sim"
[[ -f "$EXE" ]] || pfs_die "executavel nao encontrado em $BUILD_DIR/bin/ (rode sem PFS_SKIP_BUILD=1)"

if [[ "$WANT_HELP" == "1" ]]; then
    exec "$EXE" "$@"
fi

# --- 2. simulacao --------
pfs_log "executando $EXE $*"
"$EXE" "$@"

[[ -f "$CSV_OUT" ]] || pfs_die "o simulador nao gerou $CSV_OUT"
HEADER="$(head -n 1 "$CSV_OUT" | tr -d '\r')"
[[ "$HEADER" == "$PFS_CSV_HEADER" ]] \
    || pfs_die "cabecalho inesperado em $CSV_OUT: '$HEADER' (esperado '$PFS_CSV_HEADER')"
pfs_log "CSV ok: $CSV_OUT ($(( $(wc -l < "$CSV_OUT") - 1 )) pontos)"

[[ "${PFS_NO_SERVER:-0}" == "1" ]] && exit 0

# --- 3 e 4. servidor + navegador -
pfs_find_python
serve_args=(--port "${PFS_PORT:-8000}" --csv "$CSV_OUT")
[[ "${PFS_NO_BROWSER:-0}" == "1" ]] && serve_args+=(--no-browser)
exec "$PFS_PY" "$PFS_ROOT/scripts/serve.py" "${serve_args[@]}"
