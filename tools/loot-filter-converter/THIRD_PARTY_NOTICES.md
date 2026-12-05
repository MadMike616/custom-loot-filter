# Third-party notices

Loot Filter Converter's application code is Copyright (c) 2026 MadMike and licensed under MIT.

The standalone executable bundles the CPython runtime and standard library, licensed under the Python Software Foundation license and the licenses reproduced in `LICENSE-Python.txt`.

The executable is packaged with PyInstaller 6.19. Its bootloader is covered by GPL version 2 or later with the PyInstaller bootloader exception, which permits distributing bundled applications under their own license. The complete terms are reproduced in `LICENSE-PyInstaller.txt`.

The application reads D2RHUD-style filter data without embedding or executing the upstream Lua filter engine. Lua source filters are user inputs, remain the user's files, and are not bundled with this application.
