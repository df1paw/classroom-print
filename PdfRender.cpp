/*
 * PdfRender.cpp
 * (c) by Andreas Weller - https://www.andreas-weller.de/
 * GPL-2.0-or-later
 */

#include "PdfRender.h"

#include <algorithm>
#include <cstring>
#include <mutex>

#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#include <windows.h>

namespace PdfRender
{

namespace
{

// The few functions of pdfium's public C API that are used (fpdfview.h). All use the
// default calling convention on x64.
struct Api
{
	HMODULE module = nullptr;
	void (*InitLibrary)() = nullptr;
	void* (*LoadMemDocument)(const void*, int, const char*) = nullptr;
	int (*GetPageCount)(void*) = nullptr;
	void* (*LoadPage)(void*, int) = nullptr;
	void (*ClosePage)(void*) = nullptr;
	void (*CloseDocument)(void*) = nullptr;
	float (*GetPageWidthF)(void*) = nullptr;
	float (*GetPageHeightF)(void*) = nullptr;
	void* (*BitmapCreate)(int, int, int) = nullptr;
	void (*BitmapFillRect)(void*, int, int, int, int, unsigned long) = nullptr;
	void* (*BitmapGetBuffer)(void*) = nullptr;
	int (*BitmapGetStride)(void*) = nullptr;
	void (*BitmapDestroy)(void*) = nullptr;
	void (*RenderPageBitmap)(void*, void*, int, int, int, int, int, int) = nullptr;
	void (*RenderPage)(HDC, void*, int, int, int, int, int, int) = nullptr;
	unsigned long (*GetLastError)() = nullptr;
};

Api g_api;
std::wstring g_firstPath;
std::mutex g_mutex;
bool g_tried = false;

constexpr int FPDF_ANNOT = 0x01;
constexpr int FPDF_PRINTING = 0x800;

template<typename F>
bool bind(F& target, const char* name)
{
	target = reinterpret_cast<F>(reinterpret_cast<void*>(GetProcAddress(g_api.module, name)));
	return target != nullptr;
}

std::wstring moduleFolder()
{
	HMODULE self = nullptr;
	if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
	                        reinterpret_cast<LPCWSTR>(&moduleFolder), &self))
		return {};
	wchar_t path[MAX_PATH] = {};
	const DWORD n = GetModuleFileNameW(self, path, MAX_PATH);
	if (n == 0 || n >= MAX_PATH)
		return {};
	std::wstring p(path);
	return p.substr(0, p.find_last_of(L"\\/"));
}

} // namespace

namespace
{

bool writeResource(HMODULE module, int id, const std::wstring& file)
{
	HRSRC info = FindResourceW(module, MAKEINTRESOURCEW(id), reinterpret_cast<LPCWSTR>((ULONG_PTR) 10) /* RT_RCDATA */);
	if (!info)
		return false;
	const DWORD size = SizeofResource(module, info);
	HGLOBAL handle = LoadResource(module, info);
	const void* data = handle ? LockResource(handle) : nullptr;
	if (!data || size == 0)
		return false;

	WIN32_FILE_ATTRIBUTE_DATA existing;
	if (GetFileAttributesExW(file.c_str(), GetFileExInfoStandard, &existing) && existing.nFileSizeHigh == 0
	    && existing.nFileSizeLow == size)
		return true;   // same version, already there

	// via a temporary name: a half written DLL is never loaded
	const std::wstring part = file + L".part";
	HANDLE h = CreateFileW(part.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
	if (h == INVALID_HANDLE_VALUE)
		return false;
	DWORD written = 0;
	const bool ok = WriteFile(h, data, size, &written, nullptr) && written == size;
	CloseHandle(h);
	if (!ok || !MoveFileExW(part.c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING))
	{
		DeleteFileW(part.c_str());
		return false;
	}
	return true;
}

} // namespace

bool extractEmbedded(const std::wstring& directory, std::wstring& path)
{
	HMODULE self = nullptr;
	if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
	                        reinterpret_cast<LPCWSTR>(&extractEmbedded), &self))
		return false;

	CreateDirectoryW(directory.c_str(), nullptr);
	const std::wstring dll = directory + L"\\pdfium-159.0.8149.dll";
	if (!writeResource(self, 101, dll))
		return false;
	writeResource(self, 102, directory + L"\\THIRD-PARTY-LICENSES.txt");
	path = dll;
	return true;
}

void setLibraryPath(const std::wstring& path)
{
	std::lock_guard<std::mutex> lock(g_mutex);
	g_firstPath = path;
	g_tried = false;
}

bool load(std::wstring* error)
{
	std::lock_guard<std::mutex> lock(g_mutex);
	if (g_api.module)
		return true;
	if (g_tried && error)
	{
		*error = L"pdfium.dll could not be loaded";
		return false;
	}
	g_tried = true;

	std::vector<std::wstring> candidates;
	if (!g_firstPath.empty())
		candidates.push_back(g_firstPath);
	const std::wstring folder = moduleFolder();
	if (!folder.empty())
	{
		candidates.push_back(folder + L"\\classroom-print\\pdfium.dll");
		candidates.push_back(folder + L"\\..\\pdfium.dll");
		candidates.push_back(folder + L"\\pdfium.dll");
	}
	candidates.push_back(L"pdfium.dll");

	std::wstring tried;
	for (const std::wstring& c : candidates)
	{
		g_api.module = LoadLibraryExW(c.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
		if (g_api.module)
			break;
		tried += c + L"\n";
	}
	if (!g_api.module)
	{
		if (error)
			*error = L"pdfium.dll not found. Looked in:\n" + tried;
		return false;
	}

	const bool ok = bind(g_api.InitLibrary, "FPDF_InitLibrary") && bind(g_api.LoadMemDocument, "FPDF_LoadMemDocument")
	                && bind(g_api.GetPageCount, "FPDF_GetPageCount") && bind(g_api.LoadPage, "FPDF_LoadPage")
	                && bind(g_api.ClosePage, "FPDF_ClosePage") && bind(g_api.CloseDocument, "FPDF_CloseDocument")
	                && bind(g_api.GetPageWidthF, "FPDF_GetPageWidthF") && bind(g_api.GetPageHeightF, "FPDF_GetPageHeightF")
	                && bind(g_api.BitmapCreate, "FPDFBitmap_Create") && bind(g_api.BitmapFillRect, "FPDFBitmap_FillRect")
	                && bind(g_api.BitmapGetBuffer, "FPDFBitmap_GetBuffer") && bind(g_api.BitmapGetStride, "FPDFBitmap_GetStride")
	                && bind(g_api.BitmapDestroy, "FPDFBitmap_Destroy") && bind(g_api.RenderPageBitmap, "FPDF_RenderPageBitmap")
	                && bind(g_api.RenderPage, "FPDF_RenderPage") && bind(g_api.GetLastError, "FPDF_GetLastError");
	if (!ok)
	{
		FreeLibrary(g_api.module);
		g_api = Api();
		if (error)
			*error = L"pdfium.dll is missing functions (wrong version or not a pdfium build for Windows x64)";
		return false;
	}
	g_api.InitLibrary();
	return true;
}

bool isLoaded()
{
	return g_api.module != nullptr;
}

struct Document::Impl
{
	void* doc = nullptr;
	std::string data;
};

Document::Document() : m(new Impl) {}

Document::~Document()
{
	close();
	delete m;
}

bool Document::open(const std::string& pdf, std::wstring* error)
{
	close();
	if (!load(error))
		return false;
	m->data = pdf;
	m->doc = g_api.LoadMemDocument(m->data.data(), (int) m->data.size(), nullptr);
	if (!m->doc)
	{
		if (error)
			*error = L"The PDF could not be opened (pdfium error " + std::to_wstring(g_api.GetLastError()) + L")";
		m->data.clear();
		return false;
	}
	return true;
}

void Document::close()
{
	if (m->doc && g_api.CloseDocument)
		g_api.CloseDocument(m->doc);
	m->doc = nullptr;
	m->data.clear();
}

int Document::pageCount() const
{
	return m->doc ? g_api.GetPageCount(m->doc) : 0;
}

bool Document::pageSize(int index, double& width, double& height) const
{
	if (!m->doc || index < 0 || index >= pageCount())
		return false;
	void* page = g_api.LoadPage(m->doc, index);
	if (!page)
		return false;
	width = g_api.GetPageWidthF(page);
	height = g_api.GetPageHeightF(page);
	g_api.ClosePage(page);
	return width > 0 && height > 0;
}

bool Document::renderBitmap(int index, int widthPx, int& heightPx, std::vector<unsigned char>& bgra) const
{
	double w = 0, h = 0;
	if (widthPx < 16 || !pageSize(index, w, h))
		return false;
	widthPx = std::min(widthPx, 4000);
	heightPx = std::max(1, (int) (widthPx * h / w + 0.5));
	if (heightPx > 8000)
		return false;

	void* page = g_api.LoadPage(m->doc, index);
	if (!page)
		return false;
	void* bitmap = g_api.BitmapCreate(widthPx, heightPx, 0);
	if (!bitmap)
	{
		g_api.ClosePage(page);
		return false;
	}
	g_api.BitmapFillRect(bitmap, 0, 0, widthPx, heightPx, 0xFFFFFFFFul);
	g_api.RenderPageBitmap(bitmap, page, 0, 0, widthPx, heightPx, 0, FPDF_ANNOT);

	const unsigned char* src = static_cast<const unsigned char*>(g_api.BitmapGetBuffer(bitmap));
	const int stride = g_api.BitmapGetStride(bitmap);
	bgra.resize((size_t) widthPx * heightPx * 4);
	for (int y = 0; y < heightPx; ++y)
		std::memcpy(&bgra[(size_t) y * widthPx * 4], src + (size_t) y * stride, (size_t) widthPx * 4);

	g_api.BitmapDestroy(bitmap);
	g_api.ClosePage(page);
	return true;
}

bool Document::renderToDc(void* hdc, int index, int x, int y, int w, int h, int rotate) const
{
	if (!m->doc || index < 0 || index >= pageCount())
		return false;
	void* page = g_api.LoadPage(m->doc, index);
	if (!page)
		return false;
	g_api.RenderPage(static_cast<HDC>(hdc), page, x, y, w, h, rotate, FPDF_ANNOT | FPDF_PRINTING);
	g_api.ClosePage(page);
	return true;
}

} // namespace PdfRender
