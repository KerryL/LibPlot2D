# makefile (libPlot2D)
#
# Include the common definitions
include makefile.inc

# Name of the binary
TARGET = Plot2d
TARGET_DEBUG = Plot2d_d

# Directories in which to search for source files
DIRS = \
	src/gui \
	src/model \
	src/parser \
	src/renderer \
	src/renderer/primitives \
	src/utilities \
	src/utilities/math \
	src/utilities/signals

# Source files
SRC = $(foreach dir, $(DIRS), $(wildcard $(dir)/*.cpp))
VERSION_FILE = src/gitHash.cpp

# Object files
TEMP_OBJS_DEBUG = $(addprefix $(OBJDIR_DEBUG),$(SRC:.cpp=.o))
TEMP_OBJS_RELEASE = $(addprefix $(OBJDIR_RELEASE),$(SRC:.cpp=.o))
VERSION_FILE_OBJ_DEBUG = $(OBJDIR_DEBUG)$(VERSION_FILE:.cpp=.o)
VERSION_FILE_OBJ_RELEASE = $(OBJDIR_RELEASE)$(VERSION_FILE:.cpp=.o)
OBJS_DEBUG = $(filter-out $(VERSION_FILE_OBJ_DEBUG),$(TEMP_OBJS_DEBUG))
OBJS_RELEASE = $(filter-out $(VERSION_FILE_OBJ_RELEASE),$(TEMP_OBJS_RELEASE))
ALL_OBJS_DEBUG = $(OBJS_DEBUG) $(VERSION_FILE_OBJ_DEBUG)
ALL_OBJS_RELEASE = $(OBJS_RELEASE) $(VERSION_FILE_OBJ_RELEASE)

.PHONY: all debug clean version install test

all: $(TARGET)
debug: $(TARGET_DEBUG)

$(TARGET): $(OBJS_RELEASE) version_release
	$(MKDIR) $(LIBOUTDIR)
	$(AR) $(LIBOUTDIR)lib$@.a $(ALL_OBJS_RELEASE)
	$(RANLIB) $(LIBOUTDIR)lib$@.a

$(TARGET_DEBUG): $(OBJS_DEBUG) version_debug
	$(MKDIR) $(LIBOUTDIR)
	$(AR) $(LIBOUTDIR)lib$@.a $(ALL_OBJS_DEBUG)
	$(RANLIB) $(LIBOUTDIR)lib$@.a

$(OBJDIR_RELEASE)%.o: %.cpp
	$(MKDIR) $(dir $@)
	$(CC) $(CFLAGS_RELEASE) -c $< -o $@

$(OBJDIR_DEBUG)%.o: %.cpp
	$(MKDIR) $(dir $@)
	$(CC) $(CFLAGS_DEBUG) -c $< -o $@

# Builds and runs the tests (requires a display; use TEST_FILTER to run some of them)
TEST_BIN = $(BINDIR)lp2dTests
TEST_SRC = $(wildcard test/*.cpp)

test: $(TARGET)
	$(MKDIR) $(BINDIR)
	$(CC) $(CFLAGS_RELEASE) $(TEST_SRC) $(LIBOUTDIR)lib$(TARGET).a $(LDFLAGS_RELEASE) -o $(TEST_BIN)
	$(TEST_BIN) $(TEST_FILTER)

install:
	./make_pkgconfig.sh $(CURDIR)/include $(LIBOUTDIR) $(PKG_CONFIG_FILE).pc 0
	./make_pkgconfig.sh $(CURDIR)/include $(LIBOUTDIR) $(PKG_CONFIG_FILE)_d.pc 1
	$(MV) $(PKG_CONFIG_FILE).pc $(PKG_CONFIG_LOCATION)
	$(MV) $(PKG_CONFIG_FILE)_d.pc $(PKG_CONFIG_LOCATION)

version_debug:
	./getGitHash.sh
	$(MKDIR) $(dir $(VERSION_FILE_OBJ_DEBUG))
	$(CC) $(CFLAGS_DEBUG) -c $(VERSION_FILE) -o $(VERSION_FILE_OBJ_DEBUG)

version_release:
	./getGitHash.sh
	$(MKDIR) $(dir $(VERSION_FILE_OBJ_RELEASE))
	$(CC) $(CFLAGS_RELEASE) -c $(VERSION_FILE) -o $(VERSION_FILE_OBJ_RELEASE)

clean:
	$(RM) -r $(OBJDIR)
	$(RM) -r $(LIBOUTDIR)
	$(RM) $(TEST_BIN)
	$(RM) $(VERSION_FILE)
