/*
 * PrintCapture.cpp
 * (c) by Andreas Weller - https://www.andreas-weller.de/
 * GPL-2.0-or-later
 */

#include "PrintCapture.h"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <thread>
#include <vector>

#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#include <windows.h>
#include <winspool.h>
#include <aclapi.h>
#include <sddl.h>

namespace PrintCapture
{

const wchar_t* const PrinterName = L"Klassenzimmer-Druck";

namespace
{

std::atomic<bool> g_stop{ false };
std::atomic<bool> g_running{ false };
std::thread g_thread;
std::wstring g_store;
unsigned long long g_counter = 0;
std::atomic<int> g_maxAgeHours{ 24 };
std::atomic<unsigned long long> g_maxJobBytes{ 256ull * 1024 * 1024 };
std::function<void(const std::wstring&, unsigned)> g_callback;

// Only SYSTEM and administrators may read the jobs (they are students' documents).
void createSecureDirectory(const std::wstring& path)
{
	PSECURITY_DESCRIPTOR sd = nullptr;
	if (ConvertStringSecurityDescriptorToSecurityDescriptorW(L"D:P(A;OICI;GA;;;SY)(A;OICI;GA;;;BA)",
	                                                         SDDL_REVISION_1, &sd, nullptr))
	{
		SECURITY_ATTRIBUTES sa = { sizeof sa, sd, FALSE };
		CreateDirectoryW(path.c_str(), &sa);
		LocalFree(sd);
	}
	else
		CreateDirectoryW(path.c_str(), nullptr);
}

std::wstring programData()
{
	wchar_t buf[MAX_PATH] = {};
	const DWORD n = GetEnvironmentVariableW(L"ProgramData", buf, MAX_PATH);
	return (n > 0 && n < MAX_PATH) ? std::wstring(buf) : std::wstring(L"C:\\ProgramData");
}

std::wstring spoolDirectory()
{
	return programData() + L"\\ClassroomPrint\\spool";
}

std::wstring portFile()
{
	return spoolDirectory() + L"\\print.pdf";
}

// The spooler writes the file, possibly in the name of the user who prints, so ordinary users
// may create files here; they cannot list, read or delete anything. Whoever creates the file
// keeps full access to that one file (CREATOR OWNER); we move it away as soon as it is complete.
void createSpoolDirectory()
{
	PSECURITY_DESCRIPTOR sd = nullptr;
	if (ConvertStringSecurityDescriptorToSecurityDescriptorW(
	        L"D:P(A;OICI;GA;;;SY)(A;OICI;GA;;;BA)(A;OICIIO;GA;;;CO)(A;;0x1001B2;;;AU)",
	        SDDL_REVISION_1, &sd, nullptr))
	{
		SECURITY_ATTRIBUTES sa = { sizeof sa, sd, FALSE };
		CreateDirectoryW(spoolDirectory().c_str(), &sa);
		LocalFree(sd);
	}
	else
		CreateDirectoryW(spoolDirectory().c_str(), nullptr);
}

std::string toUtf8(const std::wstring& w)
{
	if (w.empty())
		return {};
	const int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int) w.size(), nullptr, 0, nullptr, nullptr);
	std::string s((size_t) n, '\0');
	WideCharToMultiByte(CP_UTF8, 0, w.data(), (int) w.size(), &s[0], n, nullptr, nullptr);
	return s;
}

std::string jsonEscape(const std::wstring& w)
{
	std::string out;
	for (char c : toUtf8(w))
	{
		switch (c)
		{
		case '"': out += "\\\""; break;
		case '\\': out += "\\\\"; break;
		case '\n': out += "\\n"; break;
		case '\r': out += "\\r"; break;
		case '\t': out += "\\t"; break;
		default:
			if ((unsigned char) c < 0x20)
			{
				char b[8];
				std::snprintf(b, sizeof b, "\\u%04x", (unsigned) c);
				out += b;
			}
			else
				out += c;
		}
	}
	return out;
}

bool writeFile(const std::wstring& path, const void* data, size_t size)
{
	HANDLE h = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
	if (h == INVALID_HANDLE_VALUE)
		return false;
	const char* p = static_cast<const char*>(data);
	bool ok = true;
	while (size > 0 && ok)
	{
		const DWORD chunk = size > (1u << 20) ? (1u << 20) : (DWORD) size;
		DWORD written = 0;
		ok = WriteFile(h, p, chunk, &written, nullptr) && written == chunk;
		p += chunk;
		size -= chunk;
	}
	CloseHandle(h);
	return ok;
}

// Information about the job the spooler is working on right now (best effort: the
// pipe carries only the PDF bytes, not who printed what).
struct JobInfo
{
	std::wstring user;
	std::wstring document;
	DWORD pages = 0;
	bool known = false;
};

JobInfo currentJob()
{
	JobInfo info;
	HANDLE printer = nullptr;
	if (!OpenPrinterW(const_cast<wchar_t*>(PrinterName), &printer, nullptr))
		return info;

	DWORD needed = 0, count = 0;
	EnumJobsW(printer, 0, 0xFFFFFFFF, 2, nullptr, 0, &needed, &count);
	if (needed > 0)
	{
		std::vector<BYTE> buf(needed);
		if (EnumJobsW(printer, 0, 0xFFFFFFFF, 2, buf.data(), needed, &needed, &count))
		{
			const JOB_INFO_2W* jobs = reinterpret_cast<const JOB_INFO_2W*>(buf.data());
			const JOB_INFO_2W* best = nullptr;
			for (DWORD i = 0; i < count; ++i)
			{
				// the job that is printing; otherwise the oldest one that is still there
				if (jobs[i].Status & JOB_STATUS_PRINTING)
				{
					best = &jobs[i];
					break;
				}
				if (!best || jobs[i].JobId < best->JobId)
					best = &jobs[i];
			}
			if (best)
			{
				info.user = best->pUserName ? best->pUserName : L"";
				info.document = best->pDocument ? best->pDocument : L"";
				info.pages = best->TotalPages;
				info.known = true;
			}
		}
	}
	ClosePrinter(printer);
	return info;
}

void purgeOld(const std::wstring& dir)
{
	WIN32_FIND_DATAW fd;
	HANDLE h = FindFirstFileW((dir + L"\\*").c_str(), &fd);
	if (h == INVALID_HANDLE_VALUE)
		return;

	FILETIME nowFt;
	GetSystemTimeAsFileTime(&nowFt);
	ULARGE_INTEGER now;
	now.LowPart = nowFt.dwLowDateTime;
	now.HighPart = nowFt.dwHighDateTime;
	const ULONGLONG maxAge = (ULONGLONG) (g_maxAgeHours > 0 ? g_maxAgeHours.load() : 24) * 3600ull * 10000000ull;

	do
	{
		if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
			continue;
		ULARGE_INTEGER t;
		t.LowPart = fd.ftLastWriteTime.dwLowDateTime;
		t.HighPart = fd.ftLastWriteTime.dwHighDateTime;
		if (now.QuadPart > t.QuadPart && now.QuadPart - t.QuadPart > maxAge)
			DeleteFileW((dir + L"\\" + fd.cFileName).c_str());
	} while (FindNextFileW(h, &fd));
	FindClose(h);
}

std::wstring nextId()
{
	FILETIME ft;
	GetSystemTimeAsFileTime(&ft);
	ULARGE_INTEGER u;
	u.LowPart = ft.dwLowDateTime;
	u.HighPart = ft.dwHighDateTime;
	wchar_t buf[64];
	std::swprintf(buf, 64, L"job-%016llx-%llu", (unsigned long long) u.QuadPart, ++g_counter);
	return buf;
}

void storeJob(const std::vector<char>& data, const JobInfo& info)
{
	createSecureDirectory(g_store);

	if (data.size() < 5 || std::string(data.data(), 5) != "%PDF-")
	{
		log(L"Job ignored: " + std::to_wstring(data.size()) + L" bytes, not a PDF");
		return;
	}

	const std::wstring id = nextId();
	const std::wstring base = g_store + L"\\" + id;

	// PDF first (under a temporary name), then the description, then rename: the
	// reader only ever sees a job that is complete, and it looks for the .json.
	if (!writeFile(base + L".part", data.data(), data.size()))
	{
		log(L"Job could not be written: " + base);
		return;
	}

	char meta[2048];
	std::snprintf(meta, sizeof meta,
	              "{\n  \"id\": \"%s\",\n  \"user\": \"%s\",\n  \"document\": \"%s\",\n  \"pages\": %lu,\n"
	              "  \"bytes\": %llu,\n  \"received\": %lld\n}\n",
	              jsonEscape(id).c_str(), jsonEscape(info.user).c_str(), jsonEscape(info.document).c_str(),
	              (unsigned long) info.pages, (unsigned long long) data.size(),
	              (long long) std::chrono::duration_cast<std::chrono::seconds>(
	                  std::chrono::system_clock::now().time_since_epoch()).count());

	if (MoveFileExW((base + L".part").c_str(), (base + L".pdf").c_str(), MOVEFILE_REPLACE_EXISTING)
	    && writeFile(base + L".json", meta, std::strlen(meta)))
	{
		log(L"Job stored: " + id + L" (" + std::to_wstring(data.size()) + L" bytes, document \""
		    + info.document + L"\", user " + info.user + L")");
		if (g_callback)
			g_callback(info.document, (unsigned) info.pages);
	}
	else
	{
		DeleteFileW((base + L".part").c_str());
		DeleteFileW((base + L".pdf").c_str());
		log(L"Job could not be completed: " + id);
	}

	purgeOld(g_store);
}

// The port of the printer is this file. The spooler opens it for the duration of one job, writes
// the finished PDF into it and closes it again. As long as it is open it cannot be renamed, so a
// successful rename is the signal "this job is complete". The next job then creates a new file.
bool readWholeFile(const std::wstring& path, std::vector<char>& data, bool& tooLarge)
{
	data.clear();
	tooLarge = false;
	HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
	                       FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
	if (h == INVALID_HANDLE_VALUE)
		return false;

	LARGE_INTEGER size = {};
	GetFileSizeEx(h, &size);
	if ((unsigned long long) size.QuadPart > g_maxJobBytes)
	{
		tooLarge = true;
		CloseHandle(h);
		return true;
	}
	data.resize((size_t) size.QuadPart);
	size_t done = 0;
	bool ok = true;
	while (done < data.size() && ok)
	{
		const DWORD want = (data.size() - done) > (1u << 20) ? (1u << 20) : (DWORD) (data.size() - done);
		DWORD got = 0;
		ok = ReadFile(h, data.data() + done, want, &got, nullptr) && got > 0;
		done += got;
	}
	CloseHandle(h);
	data.resize(done);
	return ok;
}

void watchLoop()
{
	const std::wstring file = portFile();

	JobInfo info;
	bool seen = false;
	unsigned long long lastSize = 0;
	FILETIME lastWrite = {};
	ULONGLONG stableSince = 0;

	while (!g_stop)
	{
		WIN32_FILE_ATTRIBUTE_DATA a;
		if (!GetFileAttributesExW(file.c_str(), GetFileExInfoStandard, &a))
		{
			seen = false;
			Sleep(25);
			continue;
		}

		const unsigned long long size = ((unsigned long long) a.nFileSizeHigh << 32) | a.nFileSizeLow;
		const ULONGLONG now = GetTickCount64();

		if (!seen)
		{
			seen = true;
			info = currentJob();   // the job is in the queue while the spooler writes the file
			lastSize = size;
			lastWrite = a.ftLastWriteTime;
			stableSince = now;
			log(L"The spooler started a job, document \"" + info.document + L"\"");
		}
		else if (size != lastSize || a.ftLastWriteTime.dwLowDateTime != lastWrite.dwLowDateTime
		         || a.ftLastWriteTime.dwHighDateTime != lastWrite.dwHighDateTime)
		{
			lastSize = size;
			lastWrite = a.ftLastWriteTime;
			stableSince = now;
		}
		else if (now - stableSince >= (size > 0 ? 200u : 5000u))
		{
			// unchanged for a moment: try to take the file away; this fails while the spooler holds it open
			const std::wstring tmp = g_store + L"\\incoming-" + nextId() + L".tmp";
			if (MoveFileExW(file.c_str(), tmp.c_str(), 0))
			{
				if (!info.known)
					info = currentJob();

				std::vector<char> data;
				bool tooLarge = false;
				const bool read = readWholeFile(tmp, data, tooLarge);
				DeleteFileW(tmp.c_str());

				if (tooLarge)
					log(L"Job discarded: larger than the limit");
				else if (!read)
					log(L"Job could not be read");
				else if (data.empty())
					log(L"The spooler produced an empty file");
				else
				{
					log(L"Received " + std::to_wstring(data.size()) + L" bytes");
					storeJob(data, info);
				}
				seen = false;
				continue;
			}
		}
		Sleep(25);
	}

	g_running = false;
}

// Runs powershell.exe without a window; returns its exit code (-1 = could not start / timeout).
int runPowerShell(const std::wstring& script, std::wstring& output)
{
	output.clear();
	std::wstring cmd = L"powershell.exe -NoProfile -NonInteractive -ExecutionPolicy Bypass -Command \"" + script + L"\"";

	SECURITY_ATTRIBUTES sa = { sizeof sa, nullptr, TRUE };
	HANDLE rd = nullptr, wr = nullptr;
	if (!CreatePipe(&rd, &wr, &sa, 0))
		return -1;
	SetHandleInformation(rd, HANDLE_FLAG_INHERIT, 0);

	STARTUPINFOW si = {};
	si.cb = sizeof si;
	si.dwFlags = STARTF_USESTDHANDLES;
	si.hStdOutput = wr;
	si.hStdError = wr;
	PROCESS_INFORMATION pi = {};

	std::vector<wchar_t> mutableCmd(cmd.begin(), cmd.end());
	mutableCmd.push_back(L'\0');
	if (!CreateProcessW(nullptr, mutableCmd.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi))
	{
		CloseHandle(rd);
		CloseHandle(wr);
		return -1;
	}
	CloseHandle(wr);

	std::string raw;
	char buf[1024];
	DWORD n = 0;
	while (ReadFile(rd, buf, sizeof buf, &n, nullptr) && n > 0)
		raw.append(buf, n);
	CloseHandle(rd);

	DWORD code = (DWORD) -1;
	if (WaitForSingleObject(pi.hProcess, 60000) == WAIT_OBJECT_0)
		GetExitCodeProcess(pi.hProcess, &code);
	else
		TerminateProcess(pi.hProcess, 1);
	CloseHandle(pi.hProcess);
	CloseHandle(pi.hThread);

	if (!raw.empty())
	{
		const int wn = MultiByteToWideChar(CP_OEMCP, 0, raw.data(), (int) raw.size(), nullptr, 0);
		output.resize((size_t) wn);
		MultiByteToWideChar(CP_OEMCP, 0, raw.data(), (int) raw.size(), &output[0], wn);
	}
	return (int) code;
}

} // namespace

std::wstring defaultStoreDirectory()
{
	return programData() + L"\\ClassroomPrint\\jobs";
}

void log(const std::wstring& text)
{
	const std::wstring dir = programData() + L"\\ClassroomPrint";
	CreateDirectoryW(dir.c_str(), nullptr);

	// one file, cut when it gets big
	const std::wstring file = dir + L"\\classroom-print.log";
	WIN32_FILE_ATTRIBUTE_DATA a;
	if (GetFileAttributesExW(file.c_str(), GetFileExInfoStandard, &a) && a.nFileSizeLow > 512 * 1024)
		MoveFileExW(file.c_str(), (file + L".old").c_str(), MOVEFILE_REPLACE_EXISTING);

	SYSTEMTIME t;
	GetLocalTime(&t);
	char stamp[40];
	std::snprintf(stamp, sizeof stamp, "%04d-%02d-%02d %02d:%02d:%02d  ", t.wYear, t.wMonth, t.wDay,
	              t.wHour, t.wMinute, t.wSecond);
	const std::string line = std::string(stamp) + toUtf8(text) + "\r\n";

	HANDLE h = CreateFileW(file.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
	                       OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
	if (h != INVALID_HANDLE_VALUE)
	{
		DWORD w = 0;
		WriteFile(h, line.data(), (DWORD) line.size(), &w, nullptr);
		CloseHandle(h);
	}
}

bool installPrinter(std::wstring& error)
{
	// The port is a file in the spool directory (a normal "local port" for the spooler); the driver is
	// the one Windows ships. A printer left over from a pipe-port version is rebuilt on the file port.
	createSpoolDirectory();
	const std::wstring port = portFile();
	const std::wstring name = PrinterName;
	const std::wstring script =
		std::wstring(L"$ErrorActionPreference='Stop';")
		+ L"$p=Get-Printer -Name '" + name + L"' -ErrorAction SilentlyContinue;"
		+ L"if ($p -and $p.PortName -ne '" + port + L"') { Get-PrintJob -PrinterName '" + name
		+ L"' -ErrorAction SilentlyContinue | Remove-PrintJob -ErrorAction SilentlyContinue; Remove-Printer -Name '" + name + L"'; $p=$null };"
		+ L"if (Get-PrinterPort -Name '\\\\.\\pipe\\ClassroomPrint' -ErrorAction SilentlyContinue) { Remove-PrinterPort -Name '\\\\.\\pipe\\ClassroomPrint' -ErrorAction SilentlyContinue };"
		+ L"if (-not (Get-PrinterPort -Name '" + port + L"' -ErrorAction SilentlyContinue)) { Add-PrinterPort -Name '" + port + L"' };"
		+ L"if (-not $p) { Add-Printer -Name '" + name + L"' -DriverName 'Microsoft Print To PDF' -PortName '" + port + L"' }";

	std::wstring out;
	const int rc = runPowerShell(script, out);
	if (rc != 0)
	{
		error = L"Printer could not be set up (PowerShell exit code " + std::to_wstring(rc) + L"): " + out;
		log(error);
		return false;
	}
	log(L"Printer \"" + name + L"\" is set up, port " + port);
	return true;
}

bool removePrinter(std::wstring& error)
{
	const std::wstring script =
		std::wstring(L"Remove-Printer -Name '") + PrinterName + L"' -ErrorAction SilentlyContinue;"
		+ L"Remove-PrinterPort -Name '" + portFile() + L"' -ErrorAction SilentlyContinue;"
		+ L"Remove-PrinterPort -Name '\\\\.\\pipe\\ClassroomPrint' -ErrorAction SilentlyContinue";
	std::wstring out;
	const int rc = runPowerShell(script, out);
	if (rc != 0)
	{
		error = L"Printer could not be removed (exit code " + std::to_wstring(rc) + L"): " + out;
		log(error);
		return false;
	}
	log(L"Printer removed");
	return true;
}

bool start(const std::wstring& storeDirectory)
{
	if (g_running)
		return true;
	if (g_thread.joinable())
		g_thread.join();

	g_store = storeDirectory.empty() ? defaultStoreDirectory() : storeDirectory;
	// ProgramData\ClassroomPrint and the store: create the levels one by one
	const std::wstring parent = g_store.substr(0, g_store.rfind(L'\\'));
	createSecureDirectory(parent);
	createSecureDirectory(g_store);
	createSpoolDirectory();

	g_stop = false;
	g_running = true;
	g_thread = std::thread(watchLoop);
	log(L"Print capture started, store " + g_store);
	return true;
}

void stop()
{
	if (!g_thread.joinable())
		return;
	g_stop = true;

	g_thread.join();
	g_running = false;
	log(L"Print capture stopped");
}

bool isRunning()
{
	return g_running;
}

void setLimits(int maxAgeHours, unsigned long long maxJobBytes)
{
	g_maxAgeHours = maxAgeHours > 0 ? maxAgeHours : 24;
	g_maxJobBytes = maxJobBytes > 0 ? maxJobBytes : 256ull * 1024 * 1024;
}

void setJobCallback(std::function<void(const std::wstring&, unsigned)> callback)
{
	g_callback = std::move(callback);
}

} // namespace PrintCapture
