# this code is in the public domain

# Set the project name.
PROJECT =
# MKC_FLAGS will be passed to all $(MKC) invocations.
MKC_FLAGS =
# If the project .mkc file does not have a 'clean' task,
# edit r-distclean below.

MAKEFLAGS += --no-print-directory
MKC_BUILD_LOG=mkc-build-log.txt
MKC=
MAKEFILE = $(PROJECT).mk

all:
	$(MAKE) -f $(MAKEFILE) MKC=$${MKC} TARGET=project mkccheck

.DEFAULT:
	$(MAKE) -f $(MAKEFILE) MKC=$${MKC} TARGET=r-$@ mkccheck

# macos does not handle a comment within the script correctly
mkccheck:
	@if [ "$(MKC)" = "" ]; then \
	  MKC=`which mkc` ;  \
	fi ; \
	if [ "$${MKC}" = "" ]; then \
	  MKC=./mkc/mkc ; \
	  if [ ! -f $${MKC} ]; then \
	    echo "-- Building mkc" ; \
	    $(MAKE) -f $(MAKEFILE) MKC=$${MKC} buildmkc \
	        > $(MKC_BUILD_LOG) 2>&1 ; \
	  fi ; \
	fi ; \
	: echo "Using $${MKC}" ; \
	$(MAKE) -f $(MAKEFILE) MKC=$${MKC} $(TARGET)

project:
	$(MKC) $(MKC_FLAGS) $(PROJECT).mkc

r-clean:
	$(MKC) $(MKC_FLAGS) --clean -exit $(PROJECT).mkc

r-distclean:
	# assumes that the project has a 'clean' task.
	$(MKC) -t clean $(MKC_FLAGS) $(PROJECT).mkc
	@-rm -f $(MKC_BUILD_LOG)
	$(MKC) $(MKC_FLAGS) --distclean

r-test:
	$(MKC) $(MKC_FLAGS) -t test $(PROJECT).mkc

r-install:
	$(MKC) $(MKC_FLAGS) -t install $(PROJECT).mkc

buildmkc:
	@if [ -d mkc ]; then \
	  $(MAKE) -C mkc ; \
	fi
