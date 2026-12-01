CXX      = g++
CXXFLAGS = -std=c++17 -O2 -Wall -Wextra
PYTHON   = python3
 
SRC      = src/main.cpp
BIN      = output/main
DATASET  = output/facebook.txt
TARBALL  = data/facebook.tar.gz
 
all: $(BIN)
 
$(BIN): $(SRC)
	@mkdir -p output
	$(CXX) $(CXXFLAGS) $(SRC) -o $(BIN)
 
# Genera el dataset (solo si no existe o si cambia el script / el .tar.gz)
dataset: $(DATASET)
 
$(DATASET): scripts/descargar_mapa.py $(TARBALL)
	$(PYTHON) scripts/descargar_mapa.py -i $(TARBALL) -o $(DATASET)
 
# Version pequena para pruebas rapidas
dataset-small:
	$(PYTHON) scripts/descargar_mapa.py -i $(TARBALL) -o $(DATASET) --max-nodos 500
 
run: $(BIN) $(DATASET)
	./$(BIN) $(DATASET)
 
clean:
	rm -f $(BIN) $(DATASET)
 
.PHONY: all dataset dataset-small run clean