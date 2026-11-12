# this code is in the public domain

PROJECT=myproject
MKC=mkc

.PHONY all
all: buildmkc setmkc project

.PHONY setmkc
setmkc:
	@if [ -d mkc ]; then \
	  MKC=./mkc/mkc; \
	fi

project:
	$(MKC) $(PROJECT).mkc

.PHONY clean
clean:
	./$(MKC) --clean -exit

.PHONY distclean
distclean:
	$(MKC) --clean-cache --clean -exit

# if an mkc directory is present, build mkc first

buildmkc:
	@if [ -d mkc ]; then \
	  cd mkc; \
	  $(MAKE); \
	  cd ..; \
	fi
