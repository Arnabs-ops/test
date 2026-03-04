# Minimal OpenGL black window

This project creates a minimal OpenGL window (black background) using GLFW.

Build on Windows (recommended via vcpkg):

1. Install vcpkg (if you don't have it)

```powershell
git clone https://github.com/microsoft/vcpkg.git
cd vcpkg
.\bootstrap-vcpkg.bat
.
```

2. Install GLFW:

```powershell
.\vcpkg install glfw3:x64-windows
```

3. Configure and build with CMake (adjust path to your vcpkg toolchain):

```powershell
cmake -S . -B build -A x64 -DCMAKE_TOOLCHAIN_FILE=C:/path/to/vcpkg/scripts/buildsystems/vcpkg.cmake
cmake --build build --config Release
```

4. Run the produced executable `build/Release/black_window.exe`.

If you prefer another method, install GLFW system-wide and ensure your compiler/linker can find it. On Windows, link with `opengl32`.

Build with MSYS2 (MinGW-w64)

Open the *MSYS2 MinGW 64-bit* shell and run:

```bash
# Update package DB and core system
pacman -Syu

# Install toolchain, CMake and GLFW
pacman -S --needed base-devel mingw-w64-x86_64-toolchain mingw-w64-x86_64-cmake mingw-w64-x86_64-glfw

# Configure and build from the project root
cmake -S . -B build -G "MSYS Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release

# Run the executable
./build/black_window.exe
```

Notes:
- Use the *MSYS2 MinGW 64-bit* shell so the MinGW tools and libraries are on PATH.
- Alternatively use the `-G "MinGW Makefiles"` generator and `mingw32-make -C build` to build.
