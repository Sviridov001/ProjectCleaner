#pragma once

#include <string>
#include <Windows.h>

namespace PC {
namespace Layouts {

constexpr DWORD MaxBytes = 32 * 1024 * 1024;

inline bool WriteCsv (const std::wstring& path, const std::wstring& data)
{
	const int count = WideCharToMultiByte (CP_UTF8, WC_ERR_INVALID_CHARS, data.data (), static_cast<int> (data.size ()),
										   nullptr, 0, nullptr, nullptr);
	if (count <= 0 || count > static_cast<int> (MaxBytes)) return false;
	std::string bytes (count, '\0');
	if (WideCharToMultiByte (CP_UTF8, WC_ERR_INVALID_CHARS, data.data (), static_cast<int> (data.size ()),
							 &bytes[0], count, nullptr, nullptr) != count) return false;
	// Never truncate an existing export if the write fails.
	const auto temp = path + L"." + std::to_wstring (GetCurrentProcessId ()) + L".tmp";
	HANDLE file = CreateFileW (temp.c_str (), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
	if (file == INVALID_HANDLE_VALUE) return false;
	DWORD written = 0;
	const bool ok = WriteFile (file, bytes.data (), count, &written, nullptr) && written == static_cast<DWORD> (count);
	const bool closed = CloseHandle (file) != FALSE;
	if (ok && closed && MoveFileExW (temp.c_str (), path.c_str (), MOVEFILE_REPLACE_EXISTING)) return true;
	DeleteFileW (temp.c_str ());
	return false;
}

inline bool ReadCsv (const std::wstring& path, std::wstring& data)
{
	HANDLE file = CreateFileW (path.c_str (), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
	if (file == INVALID_HANDLE_VALUE) return false;
	LARGE_INTEGER size = {};
	if (!GetFileSizeEx (file, &size) || size.QuadPart <= 0 || size.QuadPart > MaxBytes) {
		CloseHandle (file);
		return false;
	}
	std::string bytes (size.LowPart, '\0');
	DWORD read = 0;
	const bool ok = ReadFile (file, &bytes[0], size.LowPart, &read, nullptr) && read == size.LowPart;
	CloseHandle (file);
	if (!ok || bytes.find ('\0') != std::string::npos) return false;
	const int count = MultiByteToWideChar (CP_UTF8, MB_ERR_INVALID_CHARS, bytes.data (), read, nullptr, 0);
	if (count <= 0) return false;
	data.resize (count);
	return MultiByteToWideChar (CP_UTF8, MB_ERR_INVALID_CHARS, bytes.data (), read, &data[0], count) == count;
}

} // namespace Layouts
} // namespace PC
