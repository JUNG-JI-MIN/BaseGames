# GLFW vendoring

- Upstream project: GLFW, https://www.glfw.org/
- Version: 3.5.1 (official source archive, 2026-07-31)
- Source archive: https://github.com/glfw/glfw/releases/download/3.5.1/glfw-3.5.1.zip
- SHA-256: `EA79BC5FEFFC254C87291980C2D0BCE9ACEBB68C4983B79F961DCD2CB8A611A0`
- License: see `LICENSE.md` (zlib/libpng license).

The checked-in Visual Studio project builds GLFW as a static library from the
Windows backend and common source files. It does not fetch packages or depend
on a locally installed GLFW binary. GLFW is built alongside SimpleGame in all
four solution configurations (Win32/x64, Debug/Release).

The game itself remains a Windows application. A clone needs Visual Studio 2022
with the C++ desktop workload and a Windows SDK; it does not need a separate
GLFW install or GLFW runtime DLL. The MSVC runtime and GLEW are built into the
executable. A Windows system with an OpenGL 3.3 driver is still required.
