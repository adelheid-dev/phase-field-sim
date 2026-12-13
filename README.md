# phase-field-sim

[![CI](https://github.com/adelheid-dev/phase-field-sim/actions/workflows/ci.yml/badge.svg)](https://github.com/adelheid-dev/phase-field-sim/actions/workflows/ci.yml)
[![License: MIT](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)
![C++20](https://img.shields.io/badge/C%2B%2B-20-00599C.svg)
![Platforms](https://img.shields.io/badge/platform-Windows%20(MSYS2%20UCRT64)%20%7C%20Linux-lightgrey.svg)

Simulador C++20 de campo de fase complexo com partículas traçadoras advectadas pela
corrente de probabilidade, com trilhas 3D exportadas em CSV e visualizador web (Three.js).

![Visualizador 3D](docs/viewer.png)

## Estrutura

    include/pfs/core/   Vec3, PhaseField (campo circulante), Integrator (Euler, RK4)
    include/pfs/sim/    TrailBuffer, Particle, SimulationEngine
    src/                implementacao + src/app/main.cpp (executavel)
    tests/              testes unitarios (ctest) e tests/web (parser do CSV)
    web/                visualizador 3D (index.html + trails-csv.js)
    scripts/            build.sh, serve.py, plot_trails.py, common.sh
    run.sh              compila, simula e abre o visualizador

## Modelo

    Psi(r,t) = A(rho,z) * exp(i*phi(r,t))
    A(rho,z) = A0 (rho/rho0)^|m| exp(|m|/2 (1 - rho^2/rho0^2)) exp(-z^2/(2 Lz^2))
    phi      = m*theta + kz*z + eps*sin(kr*rho + n*theta - omega*t)
    J        = (hbar/M) |Psi|^2 grad(phi)
    v        = J / (|Psi|^2 + delta)          (velocidade superfluida regularizada)
    dx/dt    = v(x, t)                        (Euler ou RK4)

## Requisitos (MSYS2 UCRT64)

    pacman -S --needed mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake \
        mingw-w64-ucrt-x86_64-ninja mingw-w64-ucrt-x86_64-make \
        mingw-w64-ucrt-x86_64-python mingw-w64-ucrt-x86_64-python-matplotlib \
        mingw-w64-ucrt-x86_64-python-numpy

## Uso rápido

    ./run.sh                                  # compila se preciso, simula, serve e abre o navegador
    ./run.sh --particles 800 --steps 2500     # argumentos vão direto para o simulador

## Build e testes

Os presets do `CMakePresets.json` são a única fonte de gerador e diretório de build:

| preset          | gerador         | diretório            | uso                                 |
|-----------------|-----------------|----------------------|-------------------------------------|
| `mingw-release` | MinGW Makefiles | `build_mingw/`       | padrão no Windows (run.sh, tasks)   |
| `mingw-debug`   | MinGW Makefiles | `build_mingw_debug/` | depuração                           |
| `ninja-release` | Ninja           | `build_ninja/`       | padrão no Linux/macOS; opcional     |

    scripts/build.sh                  # configura (só se preciso) e compila
    scripts/build.sh --test           # ... e roda o ctest
    scripts/build.sh --fresh --test   # reconfigura do zero (cura build corrompido)
    PFS_PRESET=ninja-release scripts/build.sh --test

Equivalente manual: `cmake --preset mingw-release && cmake --build --preset mingw-release && ctest --preset mingw-release`.
O executável fica em `build_mingw/bin/phase_field_sim.exe`.

## Simulador

`--particles N --steps N --dt X --trail N --record-every N --integrator rk4|euler --seed N --out ARQ --snapshots ARQ --snapshot-every N`

- `trails.csv`: `particle_id,generation,point,t,x,y,z,density` (point 0 = mais antigo).
  Contém só as últimas `--trail` posições de cada partícula.
- snapshots: `step,t,particle_id,generation,x,y,z,vx,vy,vz,speed,density,age,alpha`

## Visualizador 3D

`run.sh` usa `scripts/serve.py` (servidor local na porta 8000, `PFS_PORT`), que entrega
`.js` com o MIME correto mesmo quando o Registro do Windows diz o contrário, desliga cache,
reaproveita um servidor já ativo e abre `http://localhost:8000/web/` no navegador padrão.
A página recarrega o CSV sozinha quando ele muda. Para outro arquivo: `./run.sh --out dados/x.csv`
(abre `web/?csv=dados/x.csv`). Só servir o CSV existente: `python scripts/serve.py`.

O Three.js vem do CDN `cdn.jsdelivr.net` (precisa de internet). A velocidade exibida é
derivada por diferenças finitas; a "fase (aprox.)" usa `m*theta + kz*z`.

## VS Code

Abra a pasta, selecione o preset `mingw-release` na barra do CMake Tools e use
*Terminal > Run Task*: `Run Simulation & Open 3D Web`, `pfs: build`, `pfs: test`,
`pfs: rebuild (fresh)`, `pfs: serve`, `pfs: plot`. Todas rodam no bash do MSYS2 UCRT64.

## Solução de problemas

- `ninja: error: manifest 'build.ninja' still dirty after 100 tries`: algum arquivo de
  entrada tem data no futuro ou duas ferramentas reconfiguram o mesmo diretório.
  `scripts/build.sh` detecta datas futuras; corrija com
  `find CMakeLists.txt CMakePresets.json include src tests -type f -exec touch {} +` e rode
  `scripts/build.sh --fresh --test`.
- Página preta: veja o aviso na tela / console (F12). Use `./run.sh` ou `scripts/serve.py`
  em vez de `python -m http.server`.
- `$'\r': command not found`: o script ganhou CRLF; o `.gitattributes` força LF
  (`dos2unix run.sh scripts/*.sh` corrige uma cópia já afetada).

## Licença

Distribuído sob a licença MIT. Veja [LICENSE](LICENSE).
Copyright (c) 2026 Adelaide Sousa Reis ([@adelheid-dev](https://github.com/adelheid-dev)).
