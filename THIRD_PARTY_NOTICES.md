# Third-party notices

The modal-button artwork and legacy editor frame source, plus the FrontEnd_ScrollUpBtn and FrontEnd_ScrollDownBtn arrow sheets retained for rule movement, derive from Diablo II: Resurrected. Original game artwork remains the property of Blizzard Entertainment. The legacy frame is retained in source; the six replacement panel backgrounds are original generated artwork prepared for this plugin. These asset notices are separate from the MIT license on this plugin's original code.

The build uses the official MIT-licensed [D2RLoader PluginSDK](https://github.com/D2RLoader/PluginSDK) 0.4.0. The SDK is a build dependency and is distributed by its upstream authors.

Native item-action and chat references were cross-checked against documentation in the MIT-licensed [RuffnecKk-D2RLoader-Suite](https://github.com/RuffDood/RuffnecKk-D2RLoader-Suite), copyright 2026 RuffnecKk and contributors. The runtime witnesses in this plugin were captured from the local D2R and D2RCore images.

The editor uses the SDK UI/input examples as reference for native panel resources and service registration. The applicable SDK notice follows.

MIT License

Copyright (c) 2026 D2RLoader contributors

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.

The optional I Hate TOMLs panel connection implements the public `settings-menu` version 1 interface described in [D2R-Tools’ integration guide](https://github.com/wild-healer/D2R-Tools/blob/main/plugins/i-hate-tomls/INTEGRATION.md) and `i_hate_tomls_client.h`. Its wire declarations describe that interoperability contract. Connection and editor-opening logic are implemented in this plugin; no I Hate TOMLs implementation source is included.

The compact Index artwork defaults contain factual record keys and resource paths derived from the original game’s item metadata. No item sprite/image data is included. The runtime reads mod overrides and requests artwork through the game’s own resource loader. Original game data and artwork remain the property of Blizzard Entertainment.

Inventory preview tint defaults contain factual color codes, numeric HD recolor ranges/transforms, and resource-path overrides derived from the original game’s GlobalDataHD.json and Colors.txt. No sprite, texture or shader data is included. Original game metadata and artwork remain the property of Blizzard Entertainment. The bounded metadata reader and preview integration are original MadMike code under MIT.

## Optional companion converter

The bundled Loot Filter Converter is maintained in `tools/loot-filter-converter/` under MIT. Its portable executable includes CPython and the PyInstaller bootloader; their notices and complete license texts are distributed beside the EXE. See that folder's THIRD_PARTY_NOTICES.md. No user Lua filters are bundled.
