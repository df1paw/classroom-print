/*
 * PrinterOutput.cpp
 * (c) by Andreas Weller - https://www.andreas-weller.de/
 * GPL-2.0-or-later
 */

#include "PrinterOutput.h"

#include <algorithm>
#include <set>

#include "PdfRender.h"

#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#include <windows.h>
#include <winspool.h>

namespace PrinterOutput
{

std::vector<std::wstring> listPrinters()
{
	std::vector<std::wstring> out;
	DWORD needed = 0, count = 0;
	const DWORD flags = PRINTER_ENUM_LOCAL | PRINTER_ENUM_CONNECTIONS;
	EnumPrintersW(flags, nullptr, 4, nullptr, 0, &needed, &count);
	if (needed == 0)
		return out;
	std::vector<BYTE> buf(needed);
	if (!EnumPrintersW(flags, nullptr, 4, buf.data(), needed, &needed, &count))
		return out;
	const PRINTER_INFO_4W* info = reinterpret_cast<const PRINTER_INFO_4W*>(buf.data());
	for (DWORD i = 0; i < count; ++i)
		if (info[i].pPrinterName)
			out.push_back(info[i].pPrinterName);
	std::sort(out.begin(), out.end());
	return out;
}

std::wstring defaultPrinter()
{
	DWORD size = 0;
	GetDefaultPrinterW(nullptr, &size);
	if (size == 0)
		return {};
	std::wstring name(size, L'\0');
	if (!GetDefaultPrinterW(&name[0], &size))
		return {};
	name.resize(size > 0 ? size - 1 : 0);
	return name;
}

bool parsePageRange(const std::wstring& text, int pageCount, std::vector<int>& pages)
{
	pages.clear();
	std::wstring t;
	for (wchar_t c : text)
		if (c != L' ' && c != L'\t')
			t += c;
	if (t.empty())
		return true;

	std::set<int> chosen;
	size_t pos = 0;
	while (pos <= t.size())
	{
		size_t end = t.find_first_of(L",;", pos);
		if (end == std::wstring::npos)
			end = t.size();
		const std::wstring part = t.substr(pos, end - pos);
		pos = end + 1;
		if (part.empty())
			continue;

		const size_t dash = part.find(L'-');
		try
		{
			size_t used = 0;
			int from = 0, to = 0;
			if (dash == std::wstring::npos)
			{
				from = to = std::stoi(part, &used);
				if (used != part.size())
					return false;
			}
			else
			{
				const std::wstring a = part.substr(0, dash), b = part.substr(dash + 1);
				from = a.empty() ? 1 : std::stoi(a, &used);
				if (!a.empty() && used != a.size())
					return false;
				to = b.empty() ? pageCount : std::stoi(b, &used);
				if (!b.empty() && used != b.size())
					return false;
			}
			if (from < 1 || to < from || to > pageCount)
				return false;
			for (int p = from; p <= to; ++p)
				chosen.insert(p - 1);
		}
		catch (...)
		{
			return false;
		}
	}
	pages.assign(chosen.begin(), chosen.end());
	return !pages.empty();
}

bool printPdf(const std::string& pdf, const Options& options, std::wstring& error)
{
	PdfRender::Document doc;
	if (!doc.open(pdf, &error))
		return false;
	const int total = doc.pageCount();
	if (total <= 0)
	{
		error = L"The PDF has no pages";
		return false;
	}

	std::vector<int> pages = options.pages;
	if (pages.empty())
		for (int i = 0; i < total; ++i)
			pages.push_back(i);
	for (int p : pages)
		if (p < 0 || p >= total)
		{
			error = L"Page selection outside of the document";
			return false;
		}

	HANDLE printer = nullptr;
	if (!OpenPrinterW(const_cast<wchar_t*>(options.printer.c_str()), &printer, nullptr))
	{
		error = L"Printer \"" + options.printer + L"\" cannot be opened (error " + std::to_wstring(GetLastError()) + L")";
		return false;
	}

	bool ok = false;
	HDC dc = nullptr;
	do
	{
		// Printer settings: start from the driver's defaults, set what the teacher chose, let
		// the driver check the result.
		const LONG size = DocumentPropertiesW(nullptr, printer, const_cast<wchar_t*>(options.printer.c_str()),
		                                      nullptr, nullptr, 0);
		if (size <= 0)
		{
			error = L"The printer settings cannot be read";
			break;
		}
		std::vector<BYTE> storage((size_t) size);
		DEVMODEW* dm = reinterpret_cast<DEVMODEW*>(storage.data());
		if (DocumentPropertiesW(nullptr, printer, const_cast<wchar_t*>(options.printer.c_str()), dm, nullptr,
		                        DM_OUT_BUFFER) != IDOK)
		{
			error = L"The printer settings cannot be read";
			break;
		}
		dm->dmFields |= DM_COPIES | DM_DUPLEX | DM_COLLATE;
		dm->dmCopies = (short) std::max(1, std::min(options.copies, 99));
		dm->dmDuplex = options.duplex ? DMDUP_VERTICAL : DMDUP_SIMPLEX;
		dm->dmCollate = DMCOLLATE_TRUE;
		if (options.monochrome)
		{
			dm->dmFields |= DM_COLOR;
			dm->dmColor = DMCOLOR_MONOCHROME;
		}
		DocumentPropertiesW(nullptr, printer, const_cast<wchar_t*>(options.printer.c_str()), dm, dm,
		                    DM_IN_BUFFER | DM_OUT_BUFFER);

		dc = CreateDCW(L"WINSPOOL", options.printer.c_str(), nullptr, dm);
		if (!dc)
		{
			error = L"The printer cannot be used (error " + std::to_wstring(GetLastError()) + L")";
			break;
		}

		DOCINFOW info = {};
		info.cbSize = sizeof info;
		info.lpszDocName = options.title.empty() ? L"Classroom Print" : options.title.c_str();
		if (StartDocW(dc, &info) <= 0)
		{
			error = L"The print job could not be started (error " + std::to_wstring(GetLastError()) + L")";
			break;
		}

		// The printable area of the sheet. The page is scaled to fit into it (so nothing is cut
		// off) and centered; landscape pages on a portrait sheet are turned by 90 degrees.
		const int areaW = GetDeviceCaps(dc, HORZRES);
		const int areaH = GetDeviceCaps(dc, VERTRES);

		bool pagesOk = true;
		for (int index : pages)
		{
			double pw = 0, ph = 0;
			if (!doc.pageSize(index, pw, ph))
			{
				error = L"A page could not be read";
				pagesOk = false;
				break;
			}
			const bool pagePortrait = ph >= pw;
			const bool sheetPortrait = areaH >= areaW;
			const int rotate = pagePortrait == sheetPortrait ? 0 : 1;
			if (rotate)
				std::swap(pw, ph);

			const double scale = std::min(areaW / pw, areaH / ph);
			const int w = (int) (pw * scale), h = (int) (ph * scale);
			const int x = (areaW - w) / 2, y = (areaH - h) / 2;

			if (StartPage(dc) <= 0)
			{
				error = L"A page could not be started";
				pagesOk = false;
				break;
			}
			// The origin of the device context is the top left corner of the printable area.
			const bool drawn = doc.renderToDc(dc, index, x, y, w, h, rotate);
			EndPage(dc);
			if (!drawn)
			{
				error = L"A page could not be drawn";
				pagesOk = false;
				break;
			}
		}

		if (pagesOk)
		{
			EndDoc(dc);
			ok = true;
		}
		else
			AbortDoc(dc);
	} while (false);

	if (dc)
		DeleteDC(dc);
	ClosePrinter(printer);
	return ok;
}

} // namespace PrinterOutput
