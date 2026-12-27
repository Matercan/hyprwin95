MAKEFLAGS += -j$(shell nproc)

ifeq ($(CXX),g++)
    EXTRA_FLAGS = --no-gnu-unique
else
    EXTRA_FLAGS =
endif

CXXFLAGS ?= -O2
CXXFLAGS += -shared -fPIC -std=gnu++26 

INCLUDES = `pkg-config --cflags pixman-1 libdrm hyprland libinput libudev wayland-server xkbcommon`

LIBS = -lcairo

SRC = src/main.cpp src/borderDeco.cpp src/borderppPassElement.cpp src/drawing.cpp src/rendering.cpp
OBJ = $(SRC:.cpp=.o)
TARGET = lib/hyprwin95.so

all: $(TARGET)

$(TARGET): $(OBJ)
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(EXTRA_FLAGS) $^ -o $@ $(LIBS)

src/%.o: src/%.cpp
	$(CXX) $(CXXFLAGS) $(EXTRA_FLAGS) $(INCLUDES) -c $< -o $@

clean:
	rm -f $(OBJ) ./$(TARGET)

.PHONY: all clean
