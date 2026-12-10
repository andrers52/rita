PYTHON ?= $(shell if command -v python >/dev/null 2>&1; then python -c "import sys; print(sys.executable)"; elif command -v python3 >/dev/null 2>&1; then python3 -c "import sys; print(sys.executable)"; elif command -v pyenv >/dev/null 2>&1; then pyenv which python; else echo python3; fi)
PYTHON_LIB	= librita.so
PYTHON_MODULE = rita.py
PYTHON_PROTOCOL = rita_protocol.py

all: deps
	# build python artifacts and copy to this sample folder
	$(MAKE) -C ../../src python
	cp ../../rita_lib/python/$(PYTHON_LIB) .
	cp ../../rita_lib/python/$(PYTHON_MODULE) .
	cp ../../rita_lib/python/$(PYTHON_PROTOCOL) .

deps:
	@echo "Using PYTHON=$(PYTHON)"
	$(PYTHON) -m pip install -r requirements.txt

run: all
	$(PYTHON) agentArena.py

clean:
	rm -f $(PYTHON_LIB) $(PYTHON_MODULE) $(PYTHON_PROTOCOL) *.pyc *~
