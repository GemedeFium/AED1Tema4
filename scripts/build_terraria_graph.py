#!/usr/bin/env python3
"""Descarga los ítems y recetas de Terraria Wiki y genera un grafo de dependencias."""

from pathlib import Path
import re
import time
import urllib.parse
import requests

ROOT = Path(__file__).resolve().parent.parent
OUTPUT = ROOT / "data" / "terraria.graph"

API_URL = "https://terraria.wiki.gg/api.php"
HEADERS = {
    "User-Agent": "TerrariaCraftingGraphBot/1.0 (https://github.com/aed1-terraria; educativo@uni.es)"
}

# Sustituciones directas para grupos genéricos hacia su material estándar (evita nodos virtuales extra)
GROUP_FALLBACK = {
    "any wood": "Wood",
    "any iron bar": "Iron Bar",
    "any copper bar": "Copper Bar",
    "any silver bar": "Silver Bar",
    "any gold bar": "Gold Bar",
    "any demonite bar": "Demonite Bar",
    "any cobalt bar": "Cobalt Bar",
    "any mythril bar": "Mythril Bar",
    "any adamantite bar": "Adamantite Bar",
    "any sand": "Sand Block",
    "any stone": "Stone Block",
    "any pressure plate": "Red Pressure Plate",
    "any bird": "Bird",
    "any squirrel": "Squirrel",
    "any bug": "Grubby",
    "any duck": "Duck",
    "any butterfly": "Monarch Butterfly",
    "any firefly": "Firefly",
    "any snail": "Snail",
    "any fruit": "Apple",
}


def fetch_cargo_table(table: str, fields: str, where: str = "") -> list[dict]:
    records = []
    offset = 0
    limit = 500

    while True:
        params = {
            "action": "cargoquery",
            "format": "json",
            "tables": table,
            "fields": fields,
            "limit": limit,
            "offset": offset,
        }
        if where:
            params["where"] = where

        response = requests.get(API_URL, params=params, headers=HEADERS, timeout=25)
        response.raise_for_status()
        data = response.json()

        batch = [row["title"] for row in data.get("cargoquery", [])]
        if not batch:
            break

        records.extend(batch)
        offset += limit
        time.sleep(0.25)

    return records


def clean_wiki_text(text: str) -> str:
    if not text:
        return ""
    # Eliminar etiquetas HTML <...>
    while "<" in text and ">" in text:
        ini = text.find("<")
        fin = text.find(">", ini)
        if fin == -1:
            break
        text = text[:ini] + text[fin + 1:]

    # Limpiar {{item|Nombre|...}} -> Nombre
    while "{{" in text and "}}" in text:
        ini = text.find("{{")
        fin = text.find("}}", ini)
        if fin == -1:
            break
        contenido = text[ini + 2:fin]
        partes = contenido.split("\x7c")
        nombre = partes[1] if len(partes) > 1 else partes[0]
        text = text[:ini] + nombre + text[fin + 2:]

    # Limpiar [[Nombre|Alias]] -> Nombre
    while "[[" in text and "]]" in text:
        ini = text.find("[[")
        fin = text.find("]]", ini)
        if fin == -1:
            break
        contenido = text[ini + 2:fin]
        nombre = contenido.split("\x7c")[0]
        text = text[:ini] + nombre + text[fin + 2:]

    return text.strip()


def build_image_url(raw_image: str, item_name: str) -> str:
    filename = ""
    if raw_image:
        limpio = raw_image.replace("[[", "").replace("]]", "")
        if limpio.lower().startswith("file:"):
            limpio = limpio[5:]
        limpio = limpio.split("\x7c")[0].strip()
        if limpio:
            filename = limpio

    if not filename:
        filename = f"{item_name}.png"

    clean_name = filename.replace(" ", "_")
    encoded = urllib.parse.quote(clean_name)
    return f"https://terraria.wiki.gg/wiki/Special:FilePath/{encoded}"


def parse_ingredients(raw_ingredients: str) -> list[tuple[str, int]]:
    if not raw_ingredients:
        return []

    parsed = []
    chunks = re.split(r"[\^\n]+", raw_ingredients)
    for chunk in chunks:
        chunk = chunk.strip()
        if not chunk:
            continue

        if "¦" in chunk:
            parts = [p.strip() for p in chunk.split("¦") if p.strip()]
            if len(parts) >= 2 and parts[1].isdigit():
                name = clean_wiki_text(parts[0])
                qty = int(parts[1])
                parsed.append((name, qty))
                continue
            elif len(parts) == 1:
                chunk = parts[0]

        cleaned = clean_wiki_text(chunk)
        match = re.match(r"^(.+?)(?:\s*[\*x×]\s*(\d+))?$", cleaned)
        if match:
            name = match.group(1).strip()
            qty = int(match.group(2)) if match.group(2) else 1
            if name:
                parsed.append((name, qty))

    return parsed


def main():
    print('Descargando ítems desde "terraria.wiki.gg"...')
    raw_items = fetch_cargo_table(
        table="Items",
        fields="itemid,name,image",
        where="itemid IS NOT NULL AND name IS NOT NULL",
    )

    nodes_by_name = {}
    nodes_by_id = {}

    for row in raw_items:
        try:
            item_id = int(row["itemid"])
        except (ValueError, TypeError):
            continue

        name = clean_wiki_text(str(row["name"])).replace("\t", " ").replace("\n", " ")
        if not name or item_id in nodes_by_id:
            continue

        image_url = build_image_url(row.get("image", ""), name)
        node_data = {"id": item_id, "name": name, "image": image_url}
        nodes_by_id[item_id] = node_data
        nodes_by_name[name.lower()] = node_data

    print(f"Ítems indexados: {len(nodes_by_id)}")
    print("Descargando recetas de crafteo...")

    raw_recipes = fetch_cargo_table(
        table="Recipes",
        fields="result,amount,ings,ingredients,station",
        where="result IS NOT NULL",
    )

    # Guardar una receta principal por ítem (ignorando transmutaciones de Shimmer para no crear bucles falsos)
    recetas_por_producto = {}

    for row in raw_recipes:
        result_name = clean_wiki_text(str(row.get("result", "")))
        product_node = nodes_by_name.get(result_name.lower())
        if not product_node:
            continue

        station = clean_wiki_text(str(row.get("station") or "By Hand")).replace("\t", " ").replace("\n", " ")
        if not station:
            station = "By Hand"

        # Ignorar Shimmer (descrafteo inverso) para mantener el árbol de crafteo real
        if "shimmer" in station.lower():
            continue

        pid = product_node["id"]
        # Si ya tenemos una receta principal para este ítem, no duplicar variantes alternativas
        if pid in recetas_por_producto:
            continue

        try:
            output_amount = int(row.get("amount") or 1)
        except ValueError:
            output_amount = 1

        raw_ing_str = row.get("ings") or row.get("ingredients") or ""
        ingredients = parse_ingredients(raw_ing_str)
        if not ingredients:
            continue

        aristas_receta = []
        valida = True
        for ing_name, req_qty in ingredients:
            clave = ing_name.lower()
            if clave in GROUP_FALLBACK:
                clave = GROUP_FALLBACK[clave].lower()

            ingredient_node = nodes_by_name.get(clave)
            if not ingredient_node or ingredient_node["id"] == pid:
                valida = False
                break

            aristas_receta.append((pid, ingredient_node["id"], req_qty, output_amount, station))

        if valida and aristas_receta:
            recetas_por_producto[pid] = aristas_receta

    edges = [arista for lista in recetas_por_producto.values() for arista in lista]
    sorted_nodes = sorted(nodes_by_id.values(), key=lambda n: n["id"])
    sorted_edges = sorted(edges, key=lambda e: (e[0], e[1]))

    OUTPUT.parent.mkdir(parents=True, exist_ok=True)
    with OUTPUT.open("w", encoding="utf-8") as file:
        file.write(f"{len(sorted_nodes)}\n")
        for node in sorted_nodes:
            file.write(f"{node['id']}\t{node['name']}\t{node['image']}\n")

        file.write(f"{len(sorted_edges)}\n")
        for origin, destination, req_qty, out_qty, station in sorted_edges:
            file.write(f"{origin} {destination} {req_qty} {out_qty}\t{station}\n")

    print(f"Guardados {len(sorted_nodes)} nodos y {len(sorted_edges)} aristas en {OUTPUT}")


if __name__ == "__main__":
    main()