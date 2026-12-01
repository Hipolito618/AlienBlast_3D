CXX ?= g++
CC  ?= gcc

CXXFLAGS := -Wall -Wextra -std=c++17 -g -I./Librerias
CFLAGS   := -g -I./Librerias

ifeq ($(OS),Windows_NT)
	TARGET  := main.exe
	CXXFLAGS += -DNOMINMAX -DWIN32_LEAN_AND_MEAN
	LDFLAGS := -lglfw3 -lopengl32 -lgdi32 -lassimp
	ifdef MSYSTEM
		RM_CMD = rm -f
	else
		RM_CMD = del /Q /F
	endif
else
	TARGET  := main
	LDFLAGS := -lglfw -lGL -ldl -lassimp
	RM_CMD   = rm -f
endif

OBJS := main.o stb_image.o glad.o

.PHONY: all clean run

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CXX) $(OBJS) -o $(TARGET) $(LDFLAGS)

main.o: main.cpp AABB.h SceneGeometry.h Model.h Mesh.h Camera.h Shader.h
	$(CXX) $(CXXFLAGS) -c main.cpp -o main.o

stb_image.o: stb_image.cpp stb_image.h
	$(CXX) $(CXXFLAGS) -c stb_image.cpp -o stb_image.o

glad.o: Librerias/glad.c
	$(CC) $(CFLAGS) -c Librerias/glad.c -o glad.o

run: $(TARGET)
	./$(TARGET)

clean:
	$(RM_CMD) $(OBJS) $(TARGET)
