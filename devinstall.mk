# Copyright 2026 Brad Lanam Pleasant Hill CA
#
# this makefile is only used for development and alpha releases

MAKEFILE = devinstall.mk
PREFIX = 
INST_BIN = $(PREFIX)/bin
INST_SHARE = $(PREFIX)/share/mkc

CP = cp

install:
	@if [ "$(PREFIX)" = "" ]; then echo "No prefix set"; exit 1; fi
	$(MAKE) -f $(MAKEFILE) TARGET=$@ oscheck

oscheck:
	@if [ `./utils/chkforwin.sh` = T ]; then \
	  $(MAKE) -f $(MAKEFILE) windows-$(TARGET) ; \
	else \
	  $(MAKE) -f $(MAKEFILE) other-$(TARGET) ; \
	fi

windows-install:
	$(MAKE) -f $(MAKEFILE) EXEEXT=".exe" real-$(TARGET)

other-install:
	$(MAKE) -f $(MAKEFILE) EXEEXT="" real-$(TARGET)

real-install:
	test -d $(INST_BIN) || mkdir -p $(INST_BIN)
	test -d $(INST_SHARE) || mkdir -p $(INST_SHARE)
	-test -d $(INST_SHARE)/mkc && rm -rf $(INST_SHARE)/mkc
	$(CP) mkc$(EXEEXT) $(INST_BIN)
	$(CP) -r share $(INST_SHARE)/mkc
