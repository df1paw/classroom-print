/*
 * PdfRender.h
 * (c) by Andreas Weller - https://www.andreas-weller.de/
 * GPL-2.0-or-later
 *
 * Thin wrapper around pdfium (https://pdfium.googlesource.com/pdfium/, BSD-3-Clause / Apache-2.0),
 * loaded at run time from pdfium.dll so the plugin builds and loads without it. Only the Master
 * needs the DLL (preview and printing). Plain Win32 and the standard library, no Qt.
 *
 * pdfium is not thread-safe: use everything from the GUI thread only.
 */

#pragma once

#include <string>
#include <vector>

namespace PdfRender
{

// pdfium.dll is embedded in the plugin DLL. Writes it (and its licences) to `directory` unless a
// file of the same size is already there, and returns the full path of the DLL in `path`.
// False if this build has no embedded pdfium or the directory cannot be written.
bool extractEmbedded(const std::wstring& directory, std::wstring& path);

// Optional: the first place load() looks (full path of a pdfium.dll). Call before load().
void setLibraryPath(const std::wstring& path);

// Loads pdfium.dll (once). Searched in <plugin folder>\classroom-print\, the Veyon folder, then
// the normal DLL search path. On failure `error` says where it looked.
bool load(std::wstring* error = nullptr);
bool isLoaded();

class Document
{
public:
	Document();
	~Document();
	Document(const Document&) = delete;
	Document& operator=(const Document&) = delete;

	// The data is copied; pdfium needs it for as long as the document is open.
	bool open(const std::string& pdf, std::wstring* error = nullptr);
	void close();

	int pageCount() const;
	// Page size in PDF points (1/72 inch).
	bool pageSize(int index, double& width, double& height) const;

	// White background, BGRx, top-down, tightly packed (stride = width * 4).
	bool renderBitmap(int index, int widthPx, int& heightPx, std::vector<unsigned char>& bgra) const;

	// Draws the page into a device context (printer) inside the rectangle x/y/w/h.
	// rotate: 0 = none, 1 = 90 degrees clockwise.
	bool renderToDc(void* hdc, int index, int x, int y, int w, int h, int rotate) const;

private:
	struct Impl;
	Impl* m;
};

} // namespace PdfRender
