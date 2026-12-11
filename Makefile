# Platform detection : X11 location differs between Cygwin/Linux and macOS.
# Override on the command line if needed, e.g. "make X11DIR=/usr/local".
UNAME_S:=$(shell uname -s)

ifeq ($(UNAME_S),Darwin)
# macOS : X11, Xft, fontconfig and freetype come with XQuartz (/opt/X11).
# "gcc" is Apple clang; "make CC=gcc-16" to use Homebrew GNU gcc.
X11DIR?=/opt/X11
XFTINC?=-I$(X11DIR)/include/freetype2
else
# Cygwin (and Linux)
X11DIR?=/usr/X11R6
XFTINC?=-I/usr/include/freetype2
endif

# -std=gnu17 : K&R-style code; C23 (default from gcc 15) rejects "f()" redeclarations
# -flto : lets gcc inline the small db.c accessors into em.c at link time
OPT=-std=gnu17 -O2 -flto=auto -I$(X11DIR)/include -L$(X11DIR)/lib # -s -static
CC=gcc
# used by implicit rules (e.g. type.o has no explicit rule)
CFLAGS=$(OPT)


all:			mkdb emulator Print peek ExtractObjects decompile odPrint oddecompile odemulator type cru2crp

cru2crp:		cru2crp.o
				$(CC) $(OPT) cru2crp.o -o cru2crp

cru2crp.o:		cru2crp.c
				$(CC) $(OPT) -c cru2crp.c

type:		type.o db.o
				$(CC) $(OPT) type.o db.o -o type

decompile:		decompile.o db.o
				$(CC) $(OPT) decompile.o db.o -o decompile

oddecompile:		oddecompile.o oddb.o
				$(CC) $(OPT) oddecompile.o oddb.o -o oddecompile -DWORK_ON_DISK

decompile.o:	decompile.c
				$(CC) $(OPT) -c decompile.c

oddecompile.o:	decompile.c
				$(CC) $(OPT) -c decompile.c -o oddecompile.o -DWORK_ON_DISK

emulator:		db.o em.o labels.o interface.o isobject.o 
				$(CC) $(OPT) db.o em.o labels.o interface.o isobject.o -o emulator -lXft -lfontconfig -lX11

odemulator:		oddb.o odem.o odlabels.o odinterface.o isobject.o
				$(CC) $(OPT) oddb.o odem.o odlabels.o odinterface.o isobject.o -o odemulator -lXft -lfontconfig -lX11

# Every object including db.h must be built with the same WORK_ON_DISK
# setting : struct module does not have the same layout otherwise.
odem.o:			em.c
				$(CC) $(OPT) -c em.c -o odem.o -DWORK_ON_DISK

odlabels.o:		labels.c
				$(CC) $(OPT) -c labels.c -o odlabels.o -DWORK_ON_DISK

interface.o:	interface.c
				$(CC) $(OPT) $(XFTINC) -c interface.c

odinterface.o:	interface.c
				$(CC) $(OPT) $(XFTINC) -c interface.c -o odinterface.o -DWORK_ON_DISK

isobject.o:		isobject.c 
				$(CC) $(OPT) -c isobject.c

em.o:			em.c 
				$(CC) $(OPT) -c em.c

db.o:			db.c 
				$(CC) $(OPT) -c db.c

oddb.o:			db.c 
				$(CC) $(OPT) -c db.c -DWORK_ON_DISK -o oddb.o

labels.o:		labels.c 
				$(CC) $(OPT) -c labels.c

mkdb:			mkdb.o db.o
				$(CC) $(OPT) db.o mkdb.o -o mkdb 

mkdb.o:			mkdb.c
				$(CC) $(OPT) -c mkdb.c

peek:			peek.o oddb.o
				$(CC) $(OPT) oddb.o peek.o -o peek 

peek.o:			peek.c
				$(CC) $(OPT) -c peek.c

Print:			Print.o db.o
				$(CC) $(OPT) Print.o db.o -o Print

Print.o:		Print.c
				$(CC) $(OPT) -c Print.c

odPrint:			odPrint.o oddb.o
				$(CC) $(OPT) odPrint.o oddb.o -o odPrint -DWORK_ON_DISK

odPrint.o:		Print.c
				$(CC) $(OPT) -c Print.c -DWORK_ON_DISK -o odPrint.o

ExtractObjects:	ExtractObjects.o db.o
				$(CC) $(OPT) ExtractObjects.o db.o -o ExtractObjects

ExtractObjects.o:	ExtractObjects.c
					$(CC) $(OPT) -c ExtractObjects.c


# Source archive, created in the parent directory as <directory name>.tgz
# (e.g. ../Saturn-Debugger.tgz). Book and Book_S are archived empty
# (decompile needs Book). The rom and the .db files are not archived.
DIR=$(notdir $(CURDIR))
ARCHIVE_FILES=README Makefile mk PrepBook_S \
	addresses.h db.h interface.h labels.h prologues.h libs.h libs.h.l libs.h.m \
	cru2crp.c db.c decompile.c em.c ExtractObjects.c interface.c isobject.c \
	labels.c mkdb.c peek.c Print.c type.c \
	Entries.a Book Book_S

.PHONY:	archive
archive:
		cd ..; tar cvzf $(DIR).tgz --exclude "$(DIR)/Book*/*" $(addprefix $(DIR)/,$(ARCHIVE_FILES))