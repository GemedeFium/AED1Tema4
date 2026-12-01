// Carga del grafo ego-Facebook (SNAP) en C++17
// Compilar: g++ -std=c++17 -O2 main.cpp -o fb
// Ejecutar: ./fb facebook
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace fs = std::filesystem;

class Grafo {
public:
    std::unordered_map<int, std::vector<int>> ady;  // lista de adyacencia
    std::size_t numAristas = 0;

    void addArista(int a, int b) {
        if (a == b) return;
        ady[a].push_back(b);
        ady[b].push_back(a);
    }

    // Lee todos los *.edges de la carpeta y añade el ego de cada fichero
    // (no aparece en su .edges pero es amigo de todos los que sí).
    void cargar(const std::string& carpeta) {
        for (const auto& e : fs::directory_iterator(carpeta)) {
            if (e.path().extension() != ".edges") continue;
            int ego = std::stoi(e.path().stem().string());
            std::ifstream f(e.path());
            std::unordered_set<int> miembros;
            int a, b;
            while (f >> a >> b) {
                addArista(a, b);
                miembros.insert(a);
                miembros.insert(b);
            }
            for (int m : miembros) addArista(ego, m);
        }
        // Quitar aristas duplicadas y contar
        numAristas = 0;
        for (auto& [n, v] : ady) {
            std::sort(v.begin(), v.end());
            v.erase(std::unique(v.begin(), v.end()), v.end());
            numAristas += v.size();
        }
        numAristas /= 2;
    }
};

int main(int argc, char** argv) {
    Grafo g;
    g.cargar(argc > 1 ? argv[1] : "facebook");
    std::cout << "Nodos: " << g.ady.size() << "  Aristas: " << g.numAristas << "\n";
}