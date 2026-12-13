#!/usr/bin/env python3
"""Plota em 3D as trilhas exportadas pelo phase-field-sim (fundo escuro).

Uso:
    python scripts/plot_trails.py trails.csv
    python scripts/plot_trails.py trails.csv --save trails.png --max-particles 400
"""
from __future__ import annotations

import argparse
import csv
import sys
from collections import defaultdict

import matplotlib

import numpy as np


def load_trails(path: str) -> dict[int, np.ndarray]:
    """Retorna {particle_id: array (k, 5) com colunas point, x, y, z, density}."""
    rows: dict[int, list[tuple[float, ...]]] = defaultdict(list)
    with open(path, newline="", encoding="utf-8") as fh:
        reader = csv.DictReader(fh)
        required = {"particle_id", "point", "x", "y", "z", "density"}
        if not required.issubset(reader.fieldnames or []):
            sys.exit(f"CSV sem as colunas esperadas: {sorted(required)}")
        for r in reader:
            rows[int(r["particle_id"])].append(
                (float(r["point"]), float(r["x"]), float(r["y"]), float(r["z"]), float(r["density"]))
            )
    trails = {}
    for pid, pts in rows.items():
        arr = np.asarray(pts, dtype=float)
        trails[pid] = arr[np.argsort(arr[:, 0])]
    return trails


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("csv", nargs="?", default="trails.csv", help="arquivo de trilhas (padrao: trails.csv)")
    ap.add_argument("--save", metavar="PNG", help="salva a imagem em vez de abrir a janela")
    ap.add_argument("--max-particles", type=int, default=0, help="limita o numero de trilhas (0 = todas)")
    ap.add_argument("--cmap", default="cool", help="colormap do matplotlib (padrao: cool)")
    ap.add_argument("--elev", type=float, default=28.0, help="elevacao da camera em graus")
    ap.add_argument("--azim", type=float, default=-60.0, help="azimute da camera em graus")
    ap.add_argument("--dpi", type=int, default=160)
    args = ap.parse_args()

    if args.save:
        matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    from matplotlib.colors import Normalize
    from mpl_toolkits.mplot3d.art3d import Line3DCollection

    trails = load_trails(args.csv)
    ids = sorted(trails)
    if args.max_particles > 0:
        ids = ids[: args.max_particles]

    segments, colors = [], []
    all_density = np.concatenate([trails[i][:, 4] for i in ids])
    norm = Normalize(vmin=0.0, vmax=float(all_density.max()) or 1.0)
    cmap = plt.get_cmap(args.cmap)

    for pid in ids:
        t = trails[pid]
        if len(t) < 2:
            continue
        p = t[:, 1:4]
        seg = np.stack([p[:-1], p[1:]], axis=1)
        dens = 0.5 * (t[:-1, 4] + t[1:, 4])
        rgba = cmap(norm(dens))
        # Cauda transparente -> cabeca brilhante.
        rgba[:, 3] = np.linspace(0.02, 0.9, len(seg)) ** 1.5
        segments.append(seg)
        colors.append(rgba)

    if not segments:
        sys.exit("Nenhuma trilha com 2+ pontos encontrada.")

    segments = np.concatenate(segments)
    colors = np.concatenate(colors)

    plt.style.use("dark_background")
    fig = plt.figure(figsize=(10, 9), facecolor="#05060a")
    ax = fig.add_subplot(projection="3d", facecolor="#05060a")
    ax.add_collection3d(Line3DCollection(segments, colors=colors, linewidths=0.7))

    pts = segments.reshape(-1, 3)
    lo, hi = pts.min(axis=0), pts.max(axis=0)
    center, half = 0.5 * (lo + hi), 0.5 * float((hi - lo).max())
    ax.set_xlim(center[0] - half, center[0] + half)
    ax.set_ylim(center[1] - half, center[1] + half)
    ax.set_zlim(center[2] - half, center[2] + half)
    ax.set_box_aspect((1, 1, 1))
    ax.view_init(elev=args.elev, azim=args.azim)
    ax.set_axis_off()
    ax.set_title(f"phase-field-sim  |  {len(ids)} trilhas", color="#9aa4b8", fontsize=11)

    sm = plt.cm.ScalarMappable(norm=norm, cmap=cmap)
    cb = fig.colorbar(sm, ax=ax, shrink=0.55, pad=0.02)
    cb.set_label(r"densidade $|\Psi|^2$", color="#9aa4b8")

    if args.save:
        fig.savefig(args.save, dpi=args.dpi, facecolor=fig.get_facecolor(), bbox_inches="tight")
        print(f"Imagem salva em {args.save}")
    else:
        plt.show()


if __name__ == "__main__":
    main()
