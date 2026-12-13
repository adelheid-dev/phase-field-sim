#!/usr/bin/env bash
# =============================================================================
# scripts/build.sh - configura (so se preciso), compila e opcionalmente testa,
# sempre via CMakePresets.json (fonte unica de geradores e diretorios).
#
#   scripts/build.sh                       # configura se preciso + compila tudo
#   scripts/build.sh --test                # ... + ctest
#   scripts/build.sh --fresh --test        # reconfigura do zero (cmake --fresh)
#   scripts/build.sh --target phase_field_sim
#   scripts/build.sh --preset ninja-release
#
# Preset padrao: mingw-release (Windows) / ninja-release (Linux/macOS).
# Tambem pode ser escolhido com PFS_PRESET=<nome>.
# =============================================================================
set -euo pipefail
# shellcheck source=scripts/common.sh
source "$(dirname "${BASH_SOURCE[0]}")/common.sh"
cd "$PFS_ROOT"

RUN_TESTS=0
FRESH=0
TARGET=""
while [[ $# -gt 0 ]]; do
    case "$1" in
        --test)   RUN_TESTS=1 ;;
        --fresh)  FRESH=1 ;;
        --target) [[ $# -ge 2 ]] || pfs_die "--target precisa de um valor"; TARGET="$2"; shift ;;
        --preset) [[ $# -ge 2 ]] || pfs_die "--preset precisa de um valor"; PFS_PRESET="$2"; shift ;;
        -h|--help) sed -n '3,15p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'; exit 0 ;;
        *) pfs_die "opcao desconhecida: $1 (use --help)" ;;
    esac
    shift
done

command -v cmake >/dev/null 2>&1 || pfs_die "cmake nao encontrado (pacman -S mingw-w64-ucrt-x86_64-cmake)"
pfs_check_timestamps || pfs_die "corrija as datas dos arquivos antes de compilar"

BUILD_DIR="$(pfs_preset_binary_dir "$PFS_PRESET")" || exit 1

if [[ "$FRESH" == "1" || ! -f "$BUILD_DIR/CMakeCache.txt" ]]; then
    configure_args=(--preset "$PFS_PRESET")
    [[ "$FRESH" == "1" ]] && configure_args+=(--fresh)   # CMake >= 3.24: descarta o cache
    pfs_log "configurando: cmake ${configure_args[*]}  ->  $BUILD_DIR"
    cmake "${configure_args[@]}"
fi

JOBS="$(nproc 2>/dev/null || echo 4)"
pfs_log "compilando preset '$PFS_PRESET'${TARGET:+ (alvo $TARGET)}"
if [[ -n "$TARGET" ]]; then
    cmake --build --preset "$PFS_PRESET" --parallel "$JOBS" --target "$TARGET"
else
    cmake --build --preset "$PFS_PRESET" --parallel "$JOBS"
fi

if [[ "$RUN_TESTS" == "1" ]]; then
    pfs_log "testando (ctest --preset $PFS_PRESET)"
    ctest --preset "$PFS_PRESET"
fi
