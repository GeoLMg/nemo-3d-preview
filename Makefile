PREFIX ?= /usr
CXXFLAGS ?= -O2
PKGS = libarchive libxml-2.0 libpng
nemo-3d-thumbnailer: main.cpp mesh.cpp mesh.hpp
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -std=c++17 -Wall -Wextra main.cpp mesh.cpp $(LDFLAGS) $(shell pkg-config --cflags --libs $(PKGS)) -o $@
install: nemo-3d-thumbnailer
	install -Dm755 $< "$(DESTDIR)$(PREFIX)/bin/$<"
	install -Dm644 nemo-3d.thumbnailer "$(DESTDIR)$(PREFIX)/share/thumbnailers/nemo-3d.thumbnailer"
uninstall:
	rm -f "$(DESTDIR)$(PREFIX)/bin/nemo-3d-thumbnailer" "$(DESTDIR)$(PREFIX)/share/thumbnailers/nemo-3d.thumbnailer"
check: nemo-3d-thumbnailer
	python3 test.py
clean:
	rm -f nemo-3d-thumbnailer
.PHONY: install uninstall clean check
