PYTHON_LIB	= librita.so
PYTHON_MODULE = rita.py
PYTHON_PROTOCOL = rita_protocol.py

all:
	#build python artifacts and copy to this sample folder
	$(MAKE) -C ../../src python
	cp ../../rita_lib/python/$(PYTHON_LIB) .
	cp ../../rita_lib/python/$(PYTHON_MODULE) .
	cp ../../rita_lib/python/$(PYTHON_PROTOCOL) .

clean:
	rm -f $(PYTHON_LIB) $(PYTHON_MODULE) $(PYTHON_PROTOCOL) *.pyc *~
