CXX      := g++
CXXFLAGS := -std=c++17 -Wall -Wextra -Wpedantic
DBGFLAGS := -g -O0 -DDEBUG
RELFLAGS := -O2 -DNDEBUG

TARGET   := build/medis-server
SRCDIR   := src
BUILDDIR := build

# Collect all .cpp files recursively under src/
SRCS := $(shell find $(SRCDIR) -name '*.cpp')
OBJS := $(patsubst $(SRCDIR)/%.cpp, $(BUILDDIR)/%.o, $(SRCS))

# ─── Default: release build ────────────────────────────────────────
.PHONY: all
all: CXXFLAGS += $(RELFLAGS)
all: $(TARGET)

# ─── Debug build ───────────────────────────────────────────────────
.PHONY: debug
debug: CXXFLAGS += $(DBGFLAGS)
debug: $(TARGET)

# ─── Link ──────────────────────────────────────────────────────────
$(TARGET): $(OBJS)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -o $@ $^
	@echo "✓ Built $@"

# ─── Compile each .cpp → matching .o ──────────────────────────────
$(BUILDDIR)/%.o: $(SRCDIR)/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -I$(SRCDIR) -c $< -o $@

# ─── Run ───────────────────────────────────────────────────────────
.PHONY: run
run: all
	./$(TARGET)

# ─── Clean ─────────────────────────────────────────────────────────
.PHONY: clean
clean:
	rm -rf $(BUILDDIR)
	@echo "✓ Cleaned build directory"
