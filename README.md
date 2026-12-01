# Alien Blast 3D (Hit the UFO)

Juego arcade 3D desarrollado en **C++17** con **OpenGL 3.3**, **GLFW**, **GLAD**, **GLM**, **Assimp** y **stb_image**.

---

## Controles del juego

| Entrada | Acción |
| --- | --- |
| `W A S D` / Flechas | Caminar por la sala arcade |
| Ratón | Apuntar y mirar alrededor |
| `E` o Clic Izquierdo | Agarrar una pelota de la bandeja frontal |
| Mantener Clic Izquierdo o `Espacio` | Cargar fuerza de lanzamiento (`6.0` – `14.0`) |
| Soltar Clic Izquierdo o `Espacio` | Lanzar la pelota hacia la cabina |
| `ESC` | Pausar / Reanudar (`PAUSE`) |
| `R` | Reiniciar la partida |
| `Q` o `F10` | Salir del juego |

---

## Compilación en Linux (Ubuntu / Debian)

1. Instalar dependencias:

```bash
sudo apt update
sudo apt install build-essential cmake libglfw3-dev libglm-dev libassimp-dev libgl1-mesa-dev
```

2. Compilar con **Makefile** o **g++ directo**:

```bash
make
./main
```

O manualmente:

```bash
g++ -Wall -Wextra -std=c++17 -g main.cpp stb_image.cpp Librerias/glad.c -I./Librerias -o main -lglfw -lGL -ldl -lassimp
./main
```

O con **CMake**:

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/main
```

---

## Compilación en Windows (MSYS2 MinGW64 o CMake)

### Opción 1: MSYS2 MinGW64

1. Abrir la terminal **MSYS2 MINGW64** e instalar dependencias:

```bash
pacman -S --needed mingw-w64-x86_64-toolchain mingw-w64-x86_64-cmake mingw-w64-x86_64-glfw mingw-w64-x86_64-glm mingw-w64-x86_64-assimp
```

2. Compilar con `mingw32-make` (o `make` si está instalado):

```bash
mingw32-make
./main.exe
```

O manualmente con `g++`:

```bash
g++ -Wall -Wextra -std=c++17 -g main.cpp stb_image.cpp Librerias/glad.c -I./Librerias -o main.exe -lglfw3 -lopengl32 -lgdi32 -lassimp
```

### Opción 2: CMake (MinGW64 o Visual Studio / vcpkg)

```bash
cmake -B build
cmake --build build --config Release
```

El archivo `CMakeLists.txt` copia automáticamente los shaders (`vertexShaderC.vs`, `fragmentShaderC.fs`), `Modelos/` e `Imagenes/` junto al ejecutable generado.
