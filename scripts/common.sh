# shellcheck shell=bash
# =============================================================================
# scripts/common.sh - funcoes compartilhadas por run.sh e scripts/build.sh.
# Uso: source "<raiz>/scripts/common.sh"   (nao executar diretamente)
# =============================================================================

PFS_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"

# Cabecalho exato escrito por pfs::SimulationEngine::writeTrailsCsv
# (o mesmo validado por web/trails-csv.js e lido por scripts/plot_trails.py).
# shellcheck disable=SC2034  # usado por run.sh
PFS_CSV_HEADER="particle_id,generation,point,t,x,y,z,density"

pfs_log()  { printf '\033[1;36m[pfs]\033[0m %s\n' "$*"; }
pfs_warn() { printf '\033[1;33m[pfs]\033[0m %s\n' "$*" >&2; }
pfs_die()  { printf '\033[1;31m[pfs] erro:\033[0m %s\n' "$*" >&2; exit 1; }

# MSYS2 (UCRT64/MINGW64/CLANG64/MSYS), Cygwin ou Git Bash no Windows.
# Obs.: no UCRT64 'uname -s' retorna "UCRT64_NT-...", nao "MINGW*".
pfs_is_windows() {
    case "${OSTYPE:-}" in msys*|cygwin*) return 0 ;; esac
    case "$(uname -s 2>/dev/null)" in *_NT*|MINGW*|MSYS*|CYGWIN*) return 0 ;; esac
    return 1
}

# Preset padrao: MinGW Makefiles no Windows (o fluxo comprovado), Ninja nos demais.
if [[ -z "${PFS_PRESET:-}" ]]; then
    if pfs_is_windows; then PFS_PRESET="mingw-release"; else PFS_PRESET="ninja-release"; fi
fi

# Encontra um Python 3.7+ nativo. Prioriza o do ambiente MSYS2 ativo (ucrt64/bin).
pfs_find_python() {
    [[ -n "${PFS_PY:-}" ]] && return 0
    local cand
    local -a cands=()
    [[ -n "${MINGW_PREFIX:-}" && -x "${MINGW_PREFIX}/bin/python.exe" ]] && cands+=("${MINGW_PREFIX}/bin/python.exe")
    cands+=(python3 python py)
    for cand in "${cands[@]}"; do
        # O teste executa o interpretador: descarta o atalho da Microsoft Store (python.exe vazio).
        if command -v "$cand" >/dev/null 2>&1 \
            && "$cand" -c 'import sys; sys.exit(0 if sys.version_info >= (3, 7) else 1)' >/dev/null 2>&1; then
            PFS_PY="$cand"
            return 0
        fi
    done
    pfs_die "Python 3.7+ nao encontrado (MSYS2: pacman -S mingw-w64-ucrt-x86_64-python)"
}

# Diretorio de build (relativo a raiz) de um configure preset, lido do CMakePresets.json.
pfs_preset_binary_dir() {
    pfs_find_python
    "$PFS_PY" - "$PFS_ROOT/CMakePresets.json" "$1" <<'PYEOF'
import json, sys
path, name = sys.argv[1], sys.argv[2]
with open(path, encoding="utf-8") as fh:
    presets = {p["name"]: p for p in json.load(fh)["configurePresets"]}
def binary_dir(n, seen=()):
    if n not in presets or n in seen:
        return None
    p = presets[n]
    if "binaryDir" in p:
        return p["binaryDir"]
    inh = p.get("inherits", [])
    for parent in ([inh] if isinstance(inh, str) else inh):
        d = binary_dir(parent, seen + (n,))
        if d:
            return d
    return None
if name not in presets:
    sys.exit(f"preset '{name}' nao existe em CMakePresets.json (opcoes: {', '.join(k for k, v in presets.items() if not v.get('hidden'))})")
d = binary_dir(name)
if not d:
    sys.exit(f"preset '{name}' nao define binaryDir")
print(d.replace("${sourceDir}/", "").replace("${sourceDir}", ".").replace("${presetName}", name))
PYEOF
}

# Arquivos com data no futuro fazem o Ninja/Make reconfigurar em loop
# ("manifest 'build.ninja' still dirty after 100 tries"). Tipico de .zip
# extraido com fuso horario diferente ou relogio ajustado.
pfs_check_timestamps() {
    local limit future
    limit="$(date -d '+2 minutes' '+%Y-%m-%d %H:%M:%S' 2>/dev/null)" || return 0
    future="$(cd "$PFS_ROOT" && find CMakeLists.txt CMakePresets.json include src tests \
        -type f -newermt "$limit" 2>/dev/null | head -n 10)"
    if [[ -n "$future" ]]; then
        pfs_warn "arquivos com data/hora no FUTURO (causam reconfiguracao infinita do build):"
        while IFS= read -r f; do printf '         %s\n' "$f" >&2; done <<< "$future"
        pfs_warn "corrija com:  find CMakeLists.txt CMakePresets.json include src tests -type f -exec touch {} +"
        pfs_warn "e depois:     scripts/build.sh --fresh"
        return 1
    fi
    return 0
}
