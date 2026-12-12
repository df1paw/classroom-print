# Third-party notices

Classroom Print itself is licensed under GPL-2.0-or-later (see [LICENSE](LICENSE)).
It uses or contains the following software.

## PDFium (contained)

`redist/pdfium.dll` (version 159.0.8149, Windows x64) is built by Benoit Blanchon
([pdfium-binaries](https://github.com/bblanchon/pdfium-binaries)) and taken unchanged from the
pypdfium2 5.15.2 Windows x64 package. It is contained in the plugin DLL as a resource and is only
used on the teacher computer (preview and printing).

PDFium: BSD-3-Clause / Apache-2.0, https://pdfium.googlesource.com/pdfium/

`redist/THIRD-PARTY-LICENSES.txt` holds the licence texts of PDFium and of the components built
into the binary (Abseil, AGG, FreeType, HarfBuzz, ICU, LittleCMS, libjpeg-turbo, OpenJPEG, libpng,
libtiff, zlib and others). The same file is part of the plugin DLL; the info window of the plugin
opens it (*About... > Third-party software*).

## Veyon (not contained)

The plugin is built against the headers of [Veyon](https://github.com/veyon/veyon) and linked
against `veyon-core.dll` of the installed Veyon. Veyon: (c) Veyon Community, GPL-2.0-or-later.
The build script fetches the headers from the Veyon repository; no Veyon code is stored here.

## Qt (not contained)

The plugin uses the Qt libraries delivered with Veyon (LGPL-3.0, https://www.qt.io/). It is
linked dynamically; Qt is not distributed with the plugin.

## Microsoft Print To PDF (not contained)

The printer driver "Microsoft Print To PDF" is part of Windows. It is used as installed and is
not redistributed.
