# GLEW vendoring

- Upstream project: GLEW, https://glew.sourceforge.net/
- Version: 2.1.0, matching the GLEW headers already used by this project.
- Source archive: https://github.com/nigels-com/glew/releases/download/glew-2.1.0/glew-2.1.0.zip
- SHA-256: `2700383D4DE2455F06114FBAF872684F15529D4BDC5CDEA69B5FB0E9AA7763F1`
- License: see `LICENSE.txt` (3-clause BSD license).

The application compiles `src/glew.c` directly with the selected platform and
configuration. It does not depend on a prebuilt GLEW binary or `glew32.dll`.
