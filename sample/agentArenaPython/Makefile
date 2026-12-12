VENV_PYTHON = $(abspath ../../.venv/bin/python)
PYTHON ?= $(VENV_PYTHON)
PYTHON_LIB	= librita.so
PYTHON_MODULE = rita.py
PYTHON_PROTOCOL = rita_protocol.py

all: deps
	# build python artifacts and copy to this sample folder
	$(MAKE) -C ../../src python
	cp ../../rita_lib/python/$(PYTHON_LIB) .
	cp ../../rita_lib/python/$(PYTHON_MODULE) .
	cp ../../rita_lib/python/$(PYTHON_PROTOCOL) .

# The packages come from `make setup` at the top of the repository; this only checks they are there.
deps:
	@$(PYTHON) -c "import pygame" >/dev/null 2>&1 || { echo "agentArenaPython: pygame is not installed for $(PYTHON); run 'make setup' at the top of the repository first."; exit 1; }

run: all
	$(PYTHON) agentArena.py

clean:
	rm -f $(PYTHON_LIB) $(PYTHON_MODULE) $(PYTHON_PROTOCOL) *.pyc *~
