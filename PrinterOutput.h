/*
 * PrinterOutput.h
 * (c) by Andreas Weller - https://www.andreas-weller.de/
 * GPL-2.0-or-later
 *
 * Sends a PDF to a real Windows printer (Master side): pdfium draws every page straight into
 * the printer's device context, so text and lines stay vector graphics. Plain Win32, no Qt.
 */

#pragma once

#include <string>
#include <vector>

namespace PrinterOutput
{

struct Options
{
	std::wstring printer;
	std::wstring title;
	int copies = 1;
	bool duplex = false;        // long edge
	bool monochrome = false;
	std::vector<int> pages;     // 0-based; empty = all pages
};

// All printers of this computer (local and connected network printers).
std::vector<std::wstring> listPrinters();
std::wstring defaultPrinter();

// "1-3,5" -> {0,1,2,4}. Empty text = all pages (result empty). Returns false for a text
// that is not a valid list of pages inside 1..pageCount.
bool parsePageRange(const std::wstring& text, int pageCount, std::vector<int>& pages);

bool printPdf(const std::string& pdf, const Options& options, std::wstring& error);

} // namespace PrinterOutput
