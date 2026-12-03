#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

using Id = long long;

struct Nodo {
    Id id;
    std::string nombre;
    std::string imagen;
};

struct Arco {
    int destino;
    int cant_req;
    int cant_prod;
    std::string estacion;
};

struct AristaVisual {
    int origen;
    int destino;
    int cant_req;
    int cant_prod;
    std::string estacion;
};

struct ArbolCrafteo {
    int nodo_raiz;
    int profundidad;
    int total_nodos;
    std::vector<int> nodos;
    std::vector<AristaVisual> aristas;
};

class Grafo {
public:
    explicit Grafo(const std::string& nombre_archivo) {
        std::ifstream archivo(nombre_archivo);
        if (!archivo) {
            throw std::runtime_error("No se puede abrir " + nombre_archivo);
        }

        int cantidad_nodos;
        if (!(archivo >> cantidad_nodos) || cantidad_nodos <= 0) {
            throw std::runtime_error("El fichero no contiene un número válido de nodos.");
        }
        std::string linea;
        std::getline(archivo, linea);

        nodos_.reserve(cantidad_nodos);
        adyacencia_.resize(cantidad_nodos);

        for (int i = 0; i < cantidad_nodos; ++i) {
            if (!std::getline(archivo, linea)) {
                throw std::runtime_error("Fin inesperado leyendo nodos.");
            }
            const std::size_t tab1 = linea.find('\t');
            const std::size_t tab2 = (tab1 != std::string::npos) ? linea.find('\t', tab1 + 1) : std::string::npos;
            if (tab1 == std::string::npos || tab2 == std::string::npos) {
                throw std::runtime_error("Formato inválido en línea de nodo: " + linea);
            }

            Nodo nodo{};
            nodo.id = std::stoll(linea.substr(0, tab1));
            nodo.nombre = linea.substr(tab1 + 1, tab2 - tab1 - 1);
            nodo.imagen = linea.substr(tab2 + 1);
            if (!nodo.imagen.empty() && nodo.imagen.back() == '\r') {
                nodo.imagen.pop_back();
            }

            indice_[nodo.id] = i;
            nodos_.push_back(std::move(nodo));
        }

        int cantidad_arcos;
        if (!(archivo >> cantidad_arcos) || cantidad_arcos < 0) {
            throw std::runtime_error("El fichero no contiene un número válido de arcos.");
        }
        std::getline(archivo, linea);

        for (int i = 0; i < cantidad_arcos; ++i) {
            if (!std::getline(archivo, linea)) {
                throw std::runtime_error("Fin inesperado leyendo arcos.");
            }
            const std::size_t tab = linea.find('\t');
            const std::string parte_num = (tab != std::string::npos) ? linea.substr(0, tab) : linea;
            std::string estacion = (tab != std::string::npos) ? linea.substr(tab + 1) : "By Hand";
            if (!estacion.empty() && estacion.back() == '\r') {
                estacion.pop_back();
            }

            std::istringstream iss(parte_num);
            Id origen, destino;
            int cant_req, cant_prod;
            if (!(iss >> origen >> destino >> cant_req >> cant_prod)) {
                throw std::runtime_error("No se pudo leer un arco del fichero.");
            }

            if (indice_.count(origen) && indice_.count(destino)) {
                adyacencia_[indice_.at(origen)].push_back(
                    {indice_.at(destino), cant_req, cant_prod, std::move(estacion)});
            }
        }
    }

    // Recorre todo el grafo mediante DFS y devuelve el Top 10 de árboles de crafteo más complejos
    std::vector<ArbolCrafteo> dfs() const {
        const int n = static_cast<int>(nodos_.size());
        std::vector<ArbolCrafteo> candidatos;

        for (int i = 0; i < n; ++i) {
            if (adyacencia_[i].empty()) continue;  // Ignorar materias primas sin crafteo

            std::vector<int> estado(n, 0);  // 0 = no visitado, 1 = en pila, 2 = completado
            std::unordered_set<int> nodos_visitados;
            std::vector<AristaVisual> aristas_arbol;

            const int prof = dfs_explorar(i, estado, nodos_visitados, aristas_arbol);

            ArbolCrafteo arbol{};
            arbol.nodo_raiz = i;
            arbol.profundidad = prof;
            arbol.total_nodos = static_cast<int>(nodos_visitados.size());
            arbol.nodos.assign(nodos_visitados.begin(), nodos_visitados.end());
            std::sort(arbol.nodos.begin(), arbol.nodos.end());
            arbol.aristas = std::move(aristas_arbol);

            candidatos.push_back(std::move(arbol));
        }

        // Ordenar por complejidad del árbol: primero mayor número de nodos en el árbol, luego mayor profundidad
        std::sort(candidatos.begin(), candidatos.end(), [](const ArbolCrafteo& a, const ArbolCrafteo& b) {
            if (a.total_nodos != b.total_nodos) return a.total_nodos > b.total_nodos;
            if (a.profundidad != b.profundidad) return a.profundidad > b.profundidad;
            return a.nodo_raiz < b.nodo_raiz;
        });

        const std::size_t limite = std::min<std::size_t>(10, candidatos.size());
        std::vector<ArbolCrafteo> top10(
            std::make_move_iterator(candidatos.begin()),
            std::make_move_iterator(candidatos.begin() + limite));

        std::cout << "=== TOP " << top10.size() << " ÁRBOLES DE CRAFTEO MÁS COMPLEJOS (DFS) ===\n";
        for (std::size_t i = 0; i < top10.size(); ++i) {
            const auto& arb = top10[i];
            std::cout << "  #" << (i + 1) << " " << nodos_[arb.nodo_raiz].nombre
                      << " -> " << arb.total_nodos << " ítems en el árbol, "
                      << "profundidad " << arb.profundidad << "\n";
        }

        return top10;
    }

    // Dibuja los árboles del Top 10 en un HTML interactivo con selector lateral
    void dibujar_top_arboles(const std::vector<ArbolCrafteo>& top10, const std::string& fichero) const {
        if (top10.empty()) {
            throw std::runtime_error("No hay árboles de crafteo para dibujar.");
        }

        std::ofstream html(fichero);
        if (!html) {
            throw std::runtime_error("No se puede escribir " + fichero);
        }

        // Icono SVG embebido de respaldo por si algún sprite no existe en la wiki
        const std::string fallback_svg =
            "data:image/svg+xml;utf8,<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"32\" height=\"32\">"
            "<rect width=\"32\" height=\"32\" rx=\"6\" fill=\"%23334155\" stroke=\"%2338bdf8\" stroke-width=\"2\"/>"
            "<text x=\"16\" y=\"21\" font-size=\"16\" text-anchor=\"middle\" fill=\"%23f8fafc\">?</text></svg>";

        html << "<!doctype html>\n<html lang='es'>\n<head>\n<meta charset='utf-8'>\n"
                "<meta name='referrer' content='no-referrer'>\n"
                "<title>Top 10 Árboles de Crafteo - Terraria</title>\n"
                "<script src='https://unpkg.com/vis-network/standalone/umd/vis-network.min.js'></script>\n"
                "<style>\n"
                "  body { margin: 0; font-family: system-ui, sans-serif; background: #0f172a; color: #f1f5f9; display: flex; height: 100vh; }\n"
                "  #panel { width: 340px; background: #1e293b; padding: 16px; border-right: 1px solid #334155; overflow-y: auto; }\n"
                "  #grafo { flex: 1; height: 100%; background: radial-gradient(circle at center, #1e293b 0%, #0f172a 100%); }\n"
                "  h2 { margin: 0 0 12px 0; font-size: 1.1rem; color: #38bdf8; }\n"
                "  .card { display: flex; align-items: center; gap: 10px; padding: 10px; margin-bottom: 8px; background: #0f172a; "
                "          border: 1px solid #334155; border-radius: 8px; cursor: pointer; transition: 0.15s; }\n"
                "  .card:hover, .card.activo { border-color: #38bdf8; background: #172554; }\n"
                "  .card img { width: 32px; height: 32px; object-fit: contain; image-rendering: pixelated; }\n"
                "  .rank { background: #38bdf8; color: #0f172a; font-weight: 800; padding: 2px 7px; border-radius: 4px; font-size: 0.8rem; }\n"
                "</style>\n</head>\n<body>\n"
                "<div id='panel'>\n"
                "  <h2>Top 10 Crafteos Más Complejos</h2>\n";

        for (std::size_t i = 0; i < top10.size(); ++i) {
            const auto& arb = top10[i];
            const Nodo& nd = nodos_[arb.nodo_raiz];
            html << "  <div class='card" << (i == 0 ? " activo" : "") << "' onclick='mostrarArbol(" << i << ", this)'>\n"
                    "    <span class='rank'>#" << (i + 1) << "</span>\n"
                    "    <img src='" << escapar_html(nd.imagen) << "' onerror=\"this.src='" << fallback_svg << "'\">\n"
                    "    <div><div style='font-weight:600;'>" << escapar_html(nd.nombre) << "</div>"
                    "<small style='color:#94a3b8;'>" << arb.total_nodos << " ítems · Profundidad " << arb.profundidad << "</small></div>\n"
                    "  </div>\n";
        }

        html << "</div>\n<div id='grafo'></div>\n<script>\nconst arboles = [\n";

        for (const auto& arb : top10) {
            html << "  {\n    nodos: [\n";
            for (int idx : arb.nodos) {
                const Nodo& nd = nodos_[idx];
                const bool es_raiz = (idx == arb.nodo_raiz);
                html << "      { id: " << idx
                     << ", label: '" << escapar_js(nd.nombre) << "'"
                     << ", shape: 'image'"
                     << ", image: '" << escapar_js(nd.imagen) << "'"
                     << ", brokenImage: '" << fallback_svg << "'"
                     << ", size: " << (es_raiz ? 28 : 20)
                     << ", font: { color: '" << (es_raiz ? "#facc15" : "#f8fafc") << "', size: " << (es_raiz ? 15 : 12) << ", bold: " << (es_raiz ? "true" : "false") << " } },\n";
            }
            html << "    ],\n    aristas: [\n";
            for (const auto& ar : arb.aristas) {
                html << "      { from: " << ar.origen
                     << ", to: " << ar.destino
                     << ", label: 'x" << ar.cant_req << "'"
                     << ", title: 'Mesa: " << escapar_js(ar.estacion) << " (Produce x" << ar.cant_prod << ")'"
                     << ", arrows: 'to'"
                     << ", smooth: { type: 'cubicBezier', forceDirection: 'vertical', roundness: 0.4 }"
                     << ", color: { color: '#475569', highlight: '#38bdf8' }"
                     << ", font: { color: '#94a3b8', size: 11, strokeWidth: 0 } },\n";
            }
            html << "    ]\n  },\n";
        }

        html << "];\n"
                "const container = document.getElementById('grafo');\n"
                "let network = null;\n"
                "function mostrarArbol(idx, el) {\n"
                "  document.querySelectorAll('.card').forEach(c => c.classList.remove('activo'));\n"
                "  if (el) el.classList.add('activo');\n"
                "  const data = { nodes: new vis.DataSet(arboles[idx].nodos), edges: new vis.DataSet(arboles[idx].aristas) };\n"
                "  const options = {\n"
                "    layout: { hierarchical: { enabled: true, direction: 'UD', sortMethod: 'directed', levelSeparation: 110, nodeSpacing: 130, treeSpacing: 160 } },\n"
                "    physics: false,\n"
                "    interaction: { hover: true, navigationButtons: true }\n"
                "  };\n"
                "  if (network) network.destroy();\n"
                "  network = new vis.Network(container, data, options);\n"
                "}\n"
                "mostrarArbol(0, null);\n"
                "</script>\n</body>\n</html>\n";
    }

private:
    int dfs_explorar(int actual, std::vector<int>& estado,
                     std::unordered_set<int>& nodos_visitados,
                     std::vector<AristaVisual>& aristas_arbol) const {
        nodos_visitados.insert(actual);
        if (estado[actual] != 0) {
            return 0;
        }
        estado[actual] = 1;  // En exploración

        int max_prof_hijos = 0;
        for (const Arco& arco : adyacencia_[actual]) {
            if (estado[arco.destino] == 1) {
                continue;  // Evitar retroceso si hubiera algún ciclo
            }
            aristas_arbol.push_back(
                {actual, arco.destino, arco.cant_req, arco.cant_prod, arco.estacion});

            const int prof_hijo = dfs_explorar(arco.destino, estado, nodos_visitados, aristas_arbol);
            if (prof_hijo > max_prof_hijos) {
                max_prof_hijos = prof_hijo;
            }
        }

        estado[actual] = 2;  // Completado
        return adyacencia_[actual].empty() ? 0 : (1 + max_prof_hijos);
    }

    static std::string escapar_js(const std::string& s) {
        std::string out;
        for (char c : s) {
            if (c == '\'') out += "\\'";
            else if (c == '\\') out += "\\\\";
            else out += c;
        }
        return out;
    }

    static std::string escapar_html(const std::string& s) {
        std::string out;
        for (char c : s) {
            if (c == '<') out += "\x26" "lt;";
            else if (c == '>') out += "\x26" "gt;";
            else if (c == '&') out += "\x26" "amp;";
            else if (c == '"') out += "\x26" "quot;";
            else out += c;
        }
        return out;
    }

    std::vector<Nodo> nodos_;
    std::vector<std::vector<Arco>> adyacencia_;
    std::unordered_map<Id, int> indice_;
};

int main(int argc, char* argv[]) {
    if (argc < 2) {
        std::cerr << "Uso: ./terraria FICHERO [--dibujar]\n";
        return 1;
    }

    const bool dibujar = (argc >= 3 && std::string(argv[2]) == "--dibujar");

    try {
        const Grafo grafo(argv[1]);

        // 1. Ejecutar DFS para obtener el Top 10 de árboles de crafteo más complejos
        const std::vector<ArbolCrafteo> top10 = grafo.dfs();

        // 2. Dibujar el Top 10 en pantalla con sus nodos, aristas, nombres e imágenes
        if (dibujar && !top10.empty()) {
            const std::string fichero_html = "crafteo.html";
            grafo.dibujar_top_arboles(top10, fichero_html);
            std::cout << "\nVisualización guardada en " << fichero_html << '\n';
#if defined(__APPLE__)
            const std::string abrir = "open ";
#else
            const std::string abrir =
                std::getenv("WSL_DISTRO_NAME") ? "explorer.exe " : "xdg-open ";
#endif
            if (std::system((abrir + fichero_html + " >/dev/null 2>&1 &").c_str()) != 0) {
                std::cout << "Ábrelo manualmente en el navegador.\n";
            }
        }
    } catch (const std::exception& error) {
        std::cerr << "Error: " << error.what() << '\n';
        return 1;
    }
}