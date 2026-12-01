#!/usr/bin/env python3
"""
Genera el dataset del grafo de Facebook (SNAP ego-Facebook) a partir del .tar.gz.

Formato de salida (texto plano, facil de leer desde C++):
    N M          <- numero de nodos y de aristas
    u v          <- una arista por linea (no dirigida, sin duplicados, u < v)
    u v
    ...

Uso:
    python3 scripts/descargar_mapa.py
    python3 scripts/descargar_mapa.py -i data/facebook.tar.gz -o output/facebook.txt
    python3 scripts/descargar_mapa.py --max-nodos 500      # version pequena para pruebas
"""
import argparse
import os
import re
import tarfile


def leer_grafo(ruta_tar):
    """Devuelve el conjunto de aristas (u, v) con u < v, incluyendo las del ego."""
    aristas = set()
    with tarfile.open(ruta_tar, "r:gz") as tar:
        for miembro in tar.getmembers():
            if not miembro.isfile():
                continue
            nombre = os.path.basename(miembro.name)
            f = tar.extractfile(miembro)

            # <ego>.edges : aristas entre los amigos del ego
            if nombre.endswith(".edges"):
                for linea in f.read().decode().splitlines():
                    a, b = map(int, linea.split())
                    if a != b:
                        aristas.add((min(a, b), max(a, b)))

            # <ego>.feat : cada linea es "<id_amigo> <rasgos...>".
            # El ego es amigo de todos ellos, asi que anadimos esas aristas.
            elif nombre.endswith(".feat"):
                ego = int(re.match(r"(\d+)\.feat", nombre).group(1))
                for linea in f.read().decode().splitlines():
                    amigo = int(linea.split()[0])
                    if amigo != ego:
                        aristas.add((min(ego, amigo), max(ego, amigo)))
    return aristas


def recortar(aristas, max_nodos):
    """Se queda solo con los nodos de id < max_nodos (subgrafo inducido)."""
    return {(u, v) for u, v in aristas if u < max_nodos and v < max_nodos}


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawTextHelpFormatter)
    p.add_argument("-i", "--entrada", default="data/facebook.tar.gz")
    p.add_argument("-o", "--salida", default="output/facebook.txt")
    p.add_argument("--max-nodos", type=int, default=None,
                   help="limitar a los nodos con id menor que este valor")
    args = p.parse_args()

    aristas = leer_grafo(args.entrada)
    if args.max_nodos is not None:
        aristas = recortar(aristas, args.max_nodos)

    nodos = {x for e in aristas for x in e}
    # Reetiquetar a 0..N-1 sin huecos, para poder usar vectores directamente en C++
    nuevo_id = {n: i for i, n in enumerate(sorted(nodos))}

    os.makedirs(os.path.dirname(args.salida) or ".", exist_ok=True)
    with open(args.salida, "w") as out:
        out.write(f"{len(nodos)} {len(aristas)}\n")
        for u, v in sorted((nuevo_id[a], nuevo_id[b]) for a, b in aristas):
            out.write(f"{u} {v}\n")

    print(f"Dataset generado en {args.salida}: {len(nodos)} nodos, {len(aristas)} aristas")


if __name__ == "__main__":
    main()