CXX      ?= g++
CXXFLAGS ?= -std=c++17 -O2
SRC_DIR  := src
DEPS_DIR := $(SRC_DIR)/third_party

HTTPLIB_URL := https://raw.githubusercontent.com/yhirose/cpp-httplib/master/httplib.h
JSON_URL    := https://raw.githubusercontent.com/nlohmann/json/develop/single_include/nlohmann/json.hpp

.PHONY: all deps train run clean

all: $(SRC_DIR)/tradeplacer

deps: $(DEPS_DIR)/httplib.h $(DEPS_DIR)/json.hpp

$(DEPS_DIR)/httplib.h:
	mkdir -p $(DEPS_DIR) && curl -fsSL $(HTTPLIB_URL) -o $@

$(DEPS_DIR)/json.hpp:
	mkdir -p $(DEPS_DIR) && curl -fsSL $(JSON_URL) -o $@

$(SRC_DIR)/tradeplacer: $(SRC_DIR)/tradeplacer.cpp deps
	$(CXX) $(CXXFLAGS) -I$(DEPS_DIR) $< -o $@ -lpthread -lcurl

# Train the model and write src/trained_model.pkl
train:
	cd $(SRC_DIR) && python3 political_arbitrage_detector.py

# Start the trade placer + dashboard on http://localhost:8080
run: $(SRC_DIR)/tradeplacer
	cd $(SRC_DIR) && ./tradeplacer

clean:
	rm -f $(SRC_DIR)/tradeplacer
