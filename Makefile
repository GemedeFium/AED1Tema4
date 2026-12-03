CXX := g++
CXXFLAGS := -std=c++17 -Wall -Wextra -pedantic -O2
PROGRAMA := output/terraria
FUENTE := src/main.cpp
SCRIPT_PY := scripts/build_terraria_graph.py
DATASET := data/terraria.graph
ITEM ?= Zenith
HTML := crafteo.html

.PHONY: all descargar run clean

all: $(PROGRAMA)

$(PROGRAMA): $(FUENTE)
	@mkdir -p output
	$(CXX) $(CXXFLAGS) $(FUENTE) -o $(PROGRAMA)

descargar:
	python3 $(SCRIPT_PY)

run: all
	@test -f $(DATASET) || $(MAKE) descargar
	./$(PROGRAMA) $(DATASET) --dibujar

clean:
	rm -f $(PROGRAMA)
	rm -f $(DATASET)
	rm -f $(HTML)
