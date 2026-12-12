/*
 * DefaultPrinter.cpp
 * (c) by Andreas Weller - https://www.andreas-weller.de/
 * GPL-2.0-or-later
 */

#include "DefaultPrinter.h"

#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#include <windows.h>
#include <winspool.h>

namespace DefaultPrinter
{

namespace
{

std::wstring g_previous;

std::wstring current()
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

} // namespace

bool apply(bool enable, const std::wstring& name)
{
	if (enable)
	{
		const std::wstring now = current();
		if (now == name)
			return true;
		if (g_previous.empty())
			g_previous = now;

		// Windows 10/11 otherwise sets the default printer to the last one used.
		DWORD legacy = 1;
		RegSetKeyValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows NT\\CurrentVersion\\Windows",
		                L"LegacyDefaultPrinterMode", REG_DWORD, &legacy, sizeof legacy);
		return SetDefaultPrinterW(name.c_str()) != FALSE;
	}

	if (g_previous.empty())
		return true;
	const std::wstring previous = g_previous;
	g_previous.clear();
	// Only if the student has not chosen something else in the meantime and the printer still exists.
	if (current() == name)
		return SetDefaultPrinterW(previous.c_str()) != FALSE;
	return true;
}

} // namespace DefaultPrinter
