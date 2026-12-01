CXX := g++
CXXFLAGS := -std=c++17 -Wall -Wextra -pedantic -O2
PROGRAMA := output/coloracion
FUENTE := src/main.cpp
TARBALL := data/facebook.tar.gz
DATASET := output/facebook.txt

.PHONY: all descargar run clean

all: $(PROGRAMA)

$(PROGRAMA): $(FUENTE)
	@mkdir -p output
	$(CXX) $(CXXFLAGS) $(FUENTE) -o $(PROGRAMA)

descargar:
	python3 scripts/descargar_mapa.py -i $(TARBALL) -o $(DATASET)

run: all
	@test -f $(DATASET) || $(MAKE) descargar
	./$(PROGRAMA) $(DATASET)

clean:
	rm -f $(PROGRAMA)
	rm -f $(DATASET)
	rm -f output/coloracion.txt