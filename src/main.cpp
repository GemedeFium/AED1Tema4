// Problema 6 - Coloración de grafos sobre ego-Facebook (SNAP) en C++17
// Generar dataset: python3 scripts/descargar_mapa.py   (o: make dataset)
// Compilar:        g++ -std=c++17 -O2 src/main.cpp -o output/main   (o: make)
// Ejecutar:        ./output/main output/facebook.txt   (o: make run)

// Asignar recursos a usuarios conectados de forma que dos usuarios relacionados
// nunca reciban el mismo recurso. Se busca el minimo numero de grupos (colores).

// El minimo exacto (numero cromatico) es NP-dificil, asi que se calcula:
//   - Cota superior: coloracion heuristica (degeneracion, DSATUR y mejora
//     con iterated greedy).
//   - Cota inferior: tamano de una clique (usuarios todos conectados entre si
//     necesitan colores distintos).
// Si ambas cotas coinciden, la solucion es optima.
//
// El grafo se lee de output/facebook.txt, generado por scripts/descargar_mapa.py.

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <numeric>
#include <random>
#include <string>
#include <vector>

using namespace std;
using Grafo = vector<vector<int>>;

// ---------------------------------------------------------------- lectura
bool cargarGrafo(const string& ruta, Grafo& ady) {
    ifstream in(ruta);
    if (!in) {
        cerr << "No se pudo abrir " << ruta
             << " (ejecuta 'make dataset' primero)\n";
        return false;
    }
    int n, m;
    in >> n >> m;
    ady.assign(n, {});
    int u, v;
    while (in >> u >> v) {
        if (u == v) continue;
        ady[u].push_back(v);
        ady[v].push_back(u);
    }
    for (auto& vec : ady) {  // ordenar y quitar duplicados
        sort(vec.begin(), vec.end());
        vec.erase(unique(vec.begin(), vec.end()), vec.end());
    }
    return true;
}

// ---------------------------------------------------------------- utilidades
int numColores(const vector<int>& color) {
    return color.empty() ? 0 : *max_element(color.begin(), color.end()) + 1;
}

// Comprueba que ningun par de usuarios conectados comparte color.
bool esValida(const Grafo& ady, const vector<int>& color) {
    for (int u = 0; u < (int)ady.size(); u++) {
        if (color[u] < 0) return false;
        for (int v : ady[u])
            if (color[u] == color[v]) return false;
    }
    return true;
}

// Menor color no usado por los vecinos ya coloreados de u.
int menorColorLibre(const Grafo& ady, const vector<int>& color, int u,
                    vector<int>& marca, int sello) {
    for (int v : ady[u])
        if (color[v] >= 0) marca[color[v]] = sello;
    int c = 0;
    while (marca[c] == sello) c++;
    return c;
}

// ---------------------------------------------------------------- heuristicas
// Orden de degeneracion (smallest-last): se quita repetidamente el nodo de
// menor grado. Colorear en orden inverso usa a lo sumo (degeneracion + 1) colores.
vector<int> colorearDegeneracion(const Grafo& ady, int& degeneracion) {
    int n = ady.size();
    vector<int> grado(n), orden;
    vector<char> quitado(n, 0);
    int maxG = 0;
    for (int i = 0; i < n; i++) {
        grado[i] = ady[i].size();
        maxG = max(maxG, grado[i]);
    }
    vector<vector<int>> cubo(maxG + 1);
    for (int i = 0; i < n; i++) cubo[grado[i]].push_back(i);

    degeneracion = 0;
    int g = 0;
    for (int k = 0; k < n; k++) {
        g = 0;
        int u = -1;
        for (; g <= maxG && u < 0; g++) {
            while (!cubo[g].empty()) {
                int c = cubo[g].back();
                cubo[g].pop_back();
                if (!quitado[c] && grado[c] == g) { u = c; break; }
            }
        }
        g--;
        degeneracion = max(degeneracion, g);
        quitado[u] = 1;
        orden.push_back(u);
        for (int v : ady[u])
            if (!quitado[v]) { grado[v]--; cubo[grado[v]].push_back(v); }
    }
    reverse(orden.begin(), orden.end());

    vector<int> color(n, -1), marca(maxG + 2, -1);
    int sello = 0;
    for (int u : orden) color[u] = menorColorLibre(ady, color, u, marca, sello++);
    return color;
}

// DSATUR: en cada paso se colorea el nodo con mas colores distintos entre sus
// vecinos (saturacion); a igualdad, el de mayor grado.
vector<int> colorearDSATUR(const Grafo& ady) {
    int n = ady.size();
    int maxG = 0;
    for (auto& v : ady) maxG = max(maxG, (int)v.size());

    vector<int> color(n, -1), sat(n, 0), marca(maxG + 2, -1);
    vector<vector<char>> vecinoUsa(n, vector<char>(maxG + 2, 0));

    int sello = 0;
    for (int k = 0; k < n; k++) {
        int mejor = -1;
        for (int u = 0; u < n; u++) {
            if (color[u] >= 0) continue;
            if (mejor < 0 || sat[u] > sat[mejor] ||
                (sat[u] == sat[mejor] && ady[u].size() > ady[mejor].size()))
                mejor = u;
        }
        int c = menorColorLibre(ady, color, mejor, marca, sello++);
        color[mejor] = c;
        for (int v : ady[mejor])
            if (color[v] < 0 && !vecinoUsa[v][c]) {
                vecinoUsa[v][c] = 1;
                sat[v]++;
            }
    }
    return color;
}

// ---------------------------------------------------------------- mejora
// Iterated greedy: se vuelve a colorear con un orden que agrupa las clases de
// color existentes (en orden aleatorio). Este metodo nunca aumenta el numero de
// colores y a menudo lo reduce.
vector<int> mejorarIteradoGoloso(const Grafo& ady, vector<int> color, int iteraciones) {
    int n = ady.size();
    mt19937 rng(12345);
    int maxG = 0;
    for (auto& v : ady) maxG = max(maxG, (int)v.size());
    vector<int> marca(maxG + 2, -1);
    int sello = 0;

    vector<int> mejor = color;
    int mejorK = numColores(mejor);
    for (int it = 0; it < iteraciones; it++) {
        int k = numColores(color);
        vector<vector<int>> clases(k);
        for (int u = 0; u < n; u++) clases[color[u]].push_back(u);

        vector<int> idx(k);
        iota(idx.begin(), idx.end(), 0);
        shuffle(idx.begin(), idx.end(), rng);

        vector<int> nuevo(n, -1);
        for (int c : idx)
            for (int u : clases[c])
                nuevo[u] = menorColorLibre(ady, nuevo, u, marca, sello++);

        color = nuevo;
        if (numColores(color) < mejorK) {
            mejorK = numColores(color);
            mejor = color;
        }
    }
    return mejor;
}

// ---------------------------------------------------------------- cota inferior
// Clique golosa: cualquier clique de tamano k obliga a usar al menos k colores.
int cliqueGolosa(const Grafo& ady) {
    int n = ady.size();
    int palabras = (n + 63) / 64;
    vector<vector<uint64_t>> mat(n, vector<uint64_t>(palabras, 0));
    for (int u = 0; u < n; u++)
        for (int v : ady[u]) mat[u][v / 64] |= (1ULL << (v % 64));
    auto conectados = [&](int a, int b) { return (mat[a][b / 64] >> (b % 64)) & 1ULL; };

    int mejor = 0;
    for (int ini = 0; ini < n; ini++) {
        vector<int> clique = {ini};
        vector<int> cand = ady[ini];
        sort(cand.begin(), cand.end(), [&](int a, int b) {
            return ady[a].size() > ady[b].size();
        });
        for (int c : cand) {
            bool ok = true;
            for (int q : clique)
                if (!conectados(c, q)) { ok = false; break; }
            if (ok) clique.push_back(c);
        }
        mejor = max(mejor, (int)clique.size());
    }
    return mejor;
}

// ---------------------------------------------------------------- main
int main(int argc, char* argv[]) {
    string ruta = (argc > 1) ? argv[1] : "output/facebook.txt";
    string salida = "output/coloracion.txt";

    Grafo ady;
    if (!cargarGrafo(ruta, ady)) return 1;

    int n = ady.size();
    long long suma = 0;
    for (auto& v : ady) suma += v.size();
    cout << "Usuarios: " << n << " | Relaciones: " << suma / 2 << "\n\n";

    auto t0 = chrono::steady_clock::now();
    int degeneracion;
    vector<int> cDeg = colorearDegeneracion(ady, degeneracion);
    vector<int> cDsa = colorearDSATUR(ady);
    vector<int> cMej = mejorarIteradoGoloso(ady, cDsa, 3000);
    int cota = cliqueGolosa(ady);
    auto t1 = chrono::steady_clock::now();

    if (!esValida(ady, cDeg) || !esValida(ady, cDsa) || !esValida(ady, cMej)) {
        cerr << "Error: coloracion invalida\n";
        return 1;
    }

    const vector<int>* mejorPtr = &cDeg;
    for (const vector<int>* c : {&cDsa, &cMej})
        if (numColores(*c) < numColores(*mejorPtr)) mejorPtr = c;
    const vector<int>& mejor = *mejorPtr;
    int usados = numColores(mejor);

    cout << "Cota inferior (clique):          " << cota << " grupos\n";
    cout << "Coloracion por degeneracion:     " << numColores(cDeg)
         << " grupos (maximo posible: " << degeneracion + 1 << ")\n";
    cout << "Coloracion DSATUR:               " << numColores(cDsa) << " grupos\n";
    cout << "DSATUR + iterated greedy:        " << numColores(cMej) << " grupos\n";
    cout << "Tiempo: "
         << chrono::duration<double>(t1 - t0).count() << " s\n\n";

    cout << "Minimo numero de grupos encontrado: " << usados << "\n";
    if (usados == cota)
        cout << "Es OPTIMO (coincide con la cota inferior).\n";
    else
        cout << "El minimo real esta entre " << cota << " y " << usados << ".\n";

    // Tamano de cada grupo
    vector<int> tam(usados, 0);
    for (int c : mejor) tam[c]++;
    cout << "Tamano del grupo mayor: " << *max_element(tam.begin(), tam.end())
         << " | menor: " << *min_element(tam.begin(), tam.end()) << "\n";

    // Guardar la asignacion: una linea "usuario grupo"
    ofstream out(salida);
    for (int u = 0; u < n; u++) out << u << " " << mejor[u] << "\n";
    cout << "Asignacion guardada en " << salida << "\n";
    return 0;
}