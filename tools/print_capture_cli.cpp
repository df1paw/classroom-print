// Test program for the capture part of Classroom Print (no Veyon needed).
//   print_capture_cli install   set up printer and port (as administrator)
//   print_capture_cli run       receive jobs until Enter is pressed
//   print_capture_cli remove    remove printer and port
#include "../PrintCapture.h"

#include <cstdio>
#include <cwchar>
#include <iostream>

int wmain(int argc, wchar_t** argv)
{
	const std::wstring cmd = argc > 1 ? argv[1] : L"";
	std::wstring err;
	if (cmd == L"install")
	{
		if (!PrintCapture::installPrinter(err)) { std::wprintf(L"FEHLER: %ls\n", err.c_str()); return 1; }
		std::wprintf(L"Drucker \"%ls\" eingerichtet.\n", PrintCapture::PrinterName);
		return 0;
	}
	if (cmd == L"remove")
	{
		if (!PrintCapture::removePrinter(err)) { std::wprintf(L"FEHLER: %ls\n", err.c_str()); return 1; }
		std::wprintf(L"Drucker entfernt.\n");
		return 0;
	}
	if (cmd == L"run")
	{
		PrintCapture::start(L"");
		std::wprintf(L"Warte auf Druckauftraege an \"%ls\". Ablage: %ls\nEnter beendet.\n",
		             PrintCapture::PrinterName, PrintCapture::defaultStoreDirectory().c_str());
		std::cin.get();
		PrintCapture::stop();
		return 0;
	}
	std::wprintf(L"Aufruf: print_capture_cli install | run | remove\n");
	return 2;
}
