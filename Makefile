CC ?= cc
PYTHON ?= python3
CFLAGS ?= -O2 -std=c17 -Wall -Wextra -Wpedantic -Wconversion -Wshadow
LDLIBS = -lm

.PHONY: all test clean sanitize
all: build/ape build/libvisitio.a build/libapeanalysis.a
build/visitio.o: src/visitio.c src/visitio.h src/ape.h
	mkdir -p build
	$(CC) $(CFLAGS) -fPIC -c src/visitio.c -o $@
build/data.o: src/data.c src/ape.h
	mkdir -p build
	$(CC) $(CFLAGS) -fPIC -c src/data.c -o $@
build/visitio_normalize.o: src/visitio_normalize.c src/visitio.h src/ape.h
	$(CC) $(CFLAGS) -fPIC -c $< -o $@
build/visitio_json.o: src/visitio_json.c src/visitio.h src/ape.h third_party/yyjson/yyjson.h
	$(CC) $(CFLAGS) -fPIC -c $< -o $@
build/yyjson.o: third_party/yyjson/yyjson.c third_party/yyjson/yyjson.h
	$(CC) $(CFLAGS) -fPIC -c $< -o $@
build/libvisitio.a: build/visitio.o build/data.o build/visitio_normalize.o build/visitio_json.o build/yyjson.o
	$(AR) rcs $@ $^
build/version.h: VERSION
	mkdir -p build
	sed 's/.*/#define APE_VERSION "&"/' VERSION > $@
build/analysis.o: src/analysis.c src/analysis.h src/ape.h
	mkdir -p build
	$(CC) $(CFLAGS) -c $< -o $@
build/comparison.o: src/comparison.c src/comparison.h src/ape.h
	mkdir -p build
	$(CC) $(CFLAGS) -c $< -o $@
build/libapeanalysis.a: build/analysis.o build/comparison.o
	$(AR) rcs $@ $^
build/ape: build/version.h src/main.c src/ingest.c src/ape.h src/ingest.h src/comparison.h src/analysis.h build/libapeanalysis.a build/libvisitio.a
	mkdir -p build
	$(CC) $(CFLAGS) src/main.c src/ingest.c build/libapeanalysis.a build/libvisitio.a -o $@ $(LDLIBS)

test: all
	$(PYTHON) -m unittest discover -s tests -v
sanitize:
	$(MAKE) clean
	$(MAKE) CFLAGS='-O1 -g -std=c17 -Wall -Wextra -fsanitize=address,undefined -fno-omit-frame-pointer' test
clean:
	rm -rf build


.PHONY: gui
gui: build/ape-gui build/assets/SpaceGrotesk.ttf build/assets/OFL.txt

build/assets/%: assets/gui/%
	mkdir -p build/assets
	cp $< $@

build/ape-gui: src/gui.c src/ingest.c src/ingest.h src/analysis.h build/libapeanalysis.a build/libvisitio.a
	pkg-config --exists raylib
	$(CC) $(CFLAGS) $$(pkg-config --cflags raylib) src/gui.c src/ingest.c build/libapeanalysis.a build/libvisitio.a $$(pkg-config --libs raylib) -o $@ $(LDLIBS)

.PHONY: tui
tui: build/ape-tui

build/ape-tui: src/tui.c src/ingest.c src/ingest.h src/analysis.h build/libapeanalysis.a build/libvisitio.a
	pkg-config --exists notcurses-core
	$(CC) $(CFLAGS) $$(pkg-config --cflags notcurses-core) src/tui.c src/ingest.c build/libapeanalysis.a build/libvisitio.a $$(pkg-config --libs notcurses-core) -Wl,-rpath,$$(pkg-config --variable=libdir notcurses-core) -o $@ $(LDLIBS)
