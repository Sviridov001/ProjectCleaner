// *****************************************************************************
// GitHub Release Update Checker & Self-Updater for Project Cleaner (Win32)
// *****************************************************************************

#include	"ProjectCleanerUpdater.hpp"
#include	"ProjectCleanerVersion.h"

#include	"DG.h"

#include	<Windows.h>
#include	<winhttp.h>
#include	<bcrypt.h>
#include	<shellapi.h>

#include	<cctype>
#include	<cstdint>
#include	<cstdio>
#include	<cstdlib>
#include	<cstring>
#include	<string>
#include	<utility>
#include	<vector>

#define STR_RES_REPORT			32501
#define RS_CANCEL_BUTTON		11

#define RS_UPD_TITLE			163
#define RS_UPD_NET_ERR			164
#define RS_UPD_PARSE_ERR		165
#define RS_UPD_UP_TO_DATE		166
#define RS_UPD_LATEST_VER		167
#define RS_UPD_AVAILABLE		168
#define RS_UPD_CUR_VER			169
#define RS_UPD_NEW_VER			170
#define RS_UPD_FILE				171
#define RS_UPD_NOTES			172
#define RS_UPD_BTN_UPDATE		173
#define RS_UPD_NO_ASSET			174
#define RS_UPD_DL_ERR			175
#define RS_UPD_VERIFY_ERR		176
#define RS_UPD_UAC_CANCELLED	177
#define RS_UPD_DONE_PREFIX		178
#define RS_UPD_DONE_SUFFIX		179
#define RS_UPD_APPLY_ERR		180

namespace {

static GS::UniString GetResStr (short ind)
{
	GS::UniString s;
	RSGetIndString (&s, STR_RES_REPORT, ind, ACAPI_GetOwnResModule ());
	return s;
}

static GS::UniString FormatAlertSafe (const GS::UniString& text)
{
	GS::UniString safe = text;
	safe.ReplaceAll ("%", "%%");
	return safe;
}

static GS::UniString Utf8ToUni (const std::string& utf8)
{
	return GS::UniString (utf8.c_str (), CC_UTF8);
}

static GS::UniString WideToUni (const std::wstring& w)
{
	static_assert (sizeof (wchar_t) == sizeof (GS::uchar_t), "Expected 16-bit wchar_t");
	return GS::UniString (reinterpret_cast<const GS::uchar_t*> (w.c_str ()));
}

static GS::UniString WinErrToUni (DWORD errCode)
{
	wchar_t* msgBuf = nullptr;
	DWORD len = FormatMessageW (
		FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
		nullptr, errCode, MAKELANGID (LANG_NEUTRAL, SUBLANG_DEFAULT),
		reinterpret_cast<LPWSTR> (&msgBuf), 0, nullptr);

	GS::UniString res;
	if (len > 0 && msgBuf != nullptr) {
		std::wstring w (msgBuf, len);
		while (!w.empty () && (w.back () == L'\r' || w.back () == L'\n' || w.back () == L' '))
			w.pop_back ();
		res = WideToUni (w);
	} else {
		res = GS::UniString::Printf ("Win32 error %lu", (unsigned long) errCode);
	}
	if (msgBuf != nullptr)
		LocalFree (msgBuf);
	return res;
}

static std::wstring Utf8ToWide (const std::string& s)
{
	if (s.empty ())
		return std::wstring ();
	int len = MultiByteToWideChar (CP_UTF8, 0, s.c_str (), static_cast<int> (s.size ()), nullptr, 0);
	if (len <= 0)
		return std::wstring ();
	std::wstring w (static_cast<size_t> (len), L'\0');
	MultiByteToWideChar (CP_UTF8, 0, s.c_str (), static_cast<int> (s.size ()), &w[0], len);
	return w;
}

// =============================================================================
// Minimal RFC 8259 JSON parser
// =============================================================================

struct JsonValue {
	enum Type { Null, Bool, Number, String, Array, Object };

	Type											type = Null;
	bool											boolVal = false;
	uint64_t										uintVal = 0;
	std::string										strVal;
	std::vector<JsonValue>							arrVal;
	std::vector<std::pair<std::string, JsonValue>>	objVal;

	const JsonValue* Get (const char* key) const
	{
		if (type != Object)
			return nullptr;
		for (const auto& kv : objVal) {
			if (kv.first == key)
				return &kv.second;
		}
		return nullptr;
	}
};

class JsonParser {
private:
	const char*	p;
	const char*	end;

	void SkipWs ()
	{
		while (p < end && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n'))
			++p;
	}

	static void AppendUtf8Codepoint (std::string& out, uint32_t cp)
	{
		if (cp <= 0x7F) {
			out.push_back (static_cast<char> (cp));
		} else if (cp <= 0x7FF) {
			out.push_back (static_cast<char> (0xC0 | ((cp >> 6) & 0x1F)));
			out.push_back (static_cast<char> (0x80 | (cp & 0x3F)));
		} else if (cp <= 0xFFFF) {
			out.push_back (static_cast<char> (0xE0 | ((cp >> 12) & 0x0F)));
			out.push_back (static_cast<char> (0x80 | ((cp >> 6) & 0x3F)));
			out.push_back (static_cast<char> (0x80 | (cp & 0x3F)));
		} else if (cp <= 0x10FFFF) {
			out.push_back (static_cast<char> (0xF0 | ((cp >> 18) & 0x07)));
			out.push_back (static_cast<char> (0x80 | ((cp >> 12) & 0x3F)));
			out.push_back (static_cast<char> (0x80 | ((cp >> 6) & 0x3F)));
			out.push_back (static_cast<char> (0x80 | (cp & 0x3F)));
		}
	}

	bool ParseHex4 (uint32_t& out)
	{
		if (end - p < 4)
			return false;
		uint32_t val = 0;
		for (int i = 0; i < 4; ++i) {
			char c = *p++;
			val <<= 4;
			if (c >= '0' && c <= '9') val |= static_cast<uint32_t> (c - '0');
			else if (c >= 'a' && c <= 'f') val |= static_cast<uint32_t> (c - 'a' + 10);
			else if (c >= 'A' && c <= 'F') val |= static_cast<uint32_t> (c - 'A' + 10);
			else return false;
		}
		out = val;
		return true;
	}

	bool ParseString (std::string& out)
	{
		if (p >= end || *p != '"')
			return false;
		++p;
		out.clear ();
		while (p < end) {
			char c = *p++;
			if (c == '"')
				return true;
			if (c == '\\') {
				if (p >= end)
					return false;
				char esc = *p++;
				switch (esc) {
					case '"':  out.push_back ('"');  break;
					case '\\': out.push_back ('\\'); break;
					case '/':  out.push_back ('/');  break;
					case 'b':  out.push_back ('\b'); break;
					case 'f':  out.push_back ('\f'); break;
					case 'n':  out.push_back ('\n'); break;
					case 'r':  out.push_back ('\r'); break;
					case 't':  out.push_back ('\t'); break;
					case 'u': {
						uint32_t cp = 0;
						if (!ParseHex4 (cp))
							return false;
						if (cp >= 0xD800 && cp <= 0xDBFF && (end - p) >= 6 && p[0] == '\\' && p[1] == 'u') {
							p += 2;
							uint32_t low = 0;
							if (!ParseHex4 (low))
								return false;
							if (low >= 0xDC00 && low <= 0xDFFF)
								cp = 0x10000 + (((cp - 0xD800) << 10) | (low - 0xDC00));
						}
						AppendUtf8Codepoint (out, cp);
						break;
					}
					default:
						return false;
				}
			} else {
				out.push_back (c);
			}
		}
		return false;
	}

	bool ParseNumber (uint64_t& outUint)
	{
		const char* start = p;
		if (p < end && *p == '-')
			++p;
		if (p >= end || !std::isdigit (static_cast<unsigned char> (*p)))
			return false;

		uint64_t acc = 0;
		bool nonNeg = (*start != '-');
		while (p < end && std::isdigit (static_cast<unsigned char> (*p))) {
			if (nonNeg)
				acc = acc * 10 + static_cast<uint64_t> (*p - '0');
			++p;
		}
		if (p < end && *p == '.') {
			++p;
			if (p >= end || !std::isdigit (static_cast<unsigned char> (*p)))
				return false;
			while (p < end && std::isdigit (static_cast<unsigned char> (*p)))
				++p;
		}
		if (p < end && (*p == 'e' || *p == 'E')) {
			++p;
			if (p < end && (*p == '+' || *p == '-'))
				++p;
			if (p >= end || !std::isdigit (static_cast<unsigned char> (*p)))
				return false;
			while (p < end && std::isdigit (static_cast<unsigned char> (*p)))
				++p;
		}
		outUint = nonNeg ? acc : 0;
		return true;
	}

public:
	JsonParser (const char* data, size_t len): p (data), end (data + len) {}

	bool Parse (JsonValue& out, int depth = 0)
	{
		if (depth > 64)
			return false;
		SkipWs ();
		if (p >= end)
			return false;

		char c = *p;
		if (c == '{') {
			++p;
			out = JsonValue ();
			out.type = JsonValue::Object;
			SkipWs ();
			if (p < end && *p == '}') {
				++p;
				return true;
			}
			while (true) {
				SkipWs ();
				std::string key;
				if (!ParseString (key))
					return false;
				SkipWs ();
				if (p >= end || *p != ':')
					return false;
				++p;
				JsonValue val;
				if (!Parse (val, depth + 1))
					return false;
				out.objVal.push_back (std::make_pair (std::move (key), std::move (val)));
				SkipWs ();
				if (p >= end)
					return false;
				if (*p == '}') {
					++p;
					return true;
				}
				if (*p != ',')
					return false;
				++p;
			}
		} else if (c == '[') {
			++p;
			out = JsonValue ();
			out.type = JsonValue::Array;
			SkipWs ();
			if (p < end && *p == ']') {
				++p;
				return true;
			}
			while (true) {
				JsonValue elem;
				if (!Parse (elem, depth + 1))
					return false;
				out.arrVal.push_back (std::move (elem));
				SkipWs ();
				if (p >= end)
					return false;
				if (*p == ']') {
					++p;
					return true;
				}
				if (*p != ',')
					return false;
				++p;
			}
		} else if (c == '"') {
			out = JsonValue ();
			out.type = JsonValue::String;
			return ParseString (out.strVal);
		} else if (c == 't' && end - p >= 4 && std::memcmp (p, "true", 4) == 0) {
			p += 4;
			out = JsonValue ();
			out.type = JsonValue::Bool;
			out.boolVal = true;
			return true;
		} else if (c == 'f' && end - p >= 5 && std::memcmp (p, "false", 5) == 0) {
			p += 5;
			out = JsonValue ();
			out.type = JsonValue::Bool;
			out.boolVal = false;
			return true;
		} else if (c == 'n' && end - p >= 4 && std::memcmp (p, "null", 4) == 0) {
			p += 4;
			out = JsonValue ();
			out.type = JsonValue::Null;
			return true;
		} else if (c == '-' || std::isdigit (static_cast<unsigned char> (c))) {
			out = JsonValue ();
			out.type = JsonValue::Number;
			return ParseNumber (out.uintVal);
		}
		return false;
	}
};

// =============================================================================
// SemVer comparison
// =============================================================================

struct SemVer {
	int		major = 0;
	int		minor = 0;
	int		patch = 0;
	bool	isPrerelease = false;
	bool	valid = false;
};

static SemVer ParseSemVer (const std::string& raw)
{
	SemVer v;
	size_t i = 0;
	while (i < raw.size () && std::isspace (static_cast<unsigned char> (raw[i])))
		++i;
	if (i < raw.size () && (raw[i] == 'v' || raw[i] == 'V'))
		++i;

	int parts[3] = { 0, 0, 0 };
	int partCount = 0;
	while (partCount < 3 && i < raw.size ()) {
		if (!std::isdigit (static_cast<unsigned char> (raw[i])))
			return v;
		int val = 0;
		while (i < raw.size () && std::isdigit (static_cast<unsigned char> (raw[i]))) {
			val = val * 10 + (raw[i] - '0');
			++i;
		}
		parts[partCount++] = val;
		if (i < raw.size () && raw[i] == '.') {
			++i;
		} else {
			break;
		}
	}
	if (partCount < 2)
		return v;

	if (i < raw.size () && raw[i] == '-')
		v.isPrerelease = true;

	v.major = parts[0];
	v.minor = parts[1];
	v.patch = parts[2];
	v.valid = true;
	return v;
}

static int CompareSemVer (const SemVer& a, const SemVer& b)
{
	if (a.major != b.major) return (a.major < b.major) ? -1 : 1;
	if (a.minor != b.minor) return (a.minor < b.minor) ? -1 : 1;
	if (a.patch != b.patch) return (a.patch < b.patch) ? -1 : 1;
	if (a.isPrerelease != b.isPrerelease) return a.isPrerelease ? -1 : 1;
	return 0;
}

// =============================================================================
// WinHTTP HTTPS GET
// =============================================================================

struct WinHttpHandle {
	HINTERNET h = nullptr;
	~WinHttpHandle () { if (h != nullptr) WinHttpCloseHandle (h); }
};

static bool HttpGetHttps (const std::wstring& url,
						  const wchar_t* extraHeaders,
						  size_t maxBytes,
						  std::vector<unsigned char>& outBody,
						  DWORD& outStatusCode,
						  GS::UniString& outError)
{
	outBody.clear ();
	outStatusCode = 0;

	URL_COMPONENTSW uc = {};
	uc.dwStructSize = sizeof (uc);
	std::vector<wchar_t> hostBuf (256, L'\0');
	std::vector<wchar_t> pathBuf (4096, L'\0');
	uc.lpszHostName = hostBuf.data ();
	uc.dwHostNameLength = static_cast<DWORD> (hostBuf.size ());
	uc.lpszUrlPath = pathBuf.data ();
	uc.dwUrlPathLength = static_cast<DWORD> (pathBuf.size ());

	if (!WinHttpCrackUrl (url.c_str (), static_cast<DWORD> (url.size ()), 0, &uc)) {
		outError = WinErrToUni (GetLastError ());
		return false;
	}
	if (uc.nScheme != INTERNET_SCHEME_HTTPS) {
		outError = GS::UniString ("HTTPS URL required");
		return false;
	}

	WinHttpHandle session;
	const std::wstring ua = std::wstring (L"ProjectCleaner-Updater/") + PC_VERSION_WSTR;
	session.h = WinHttpOpen (ua.c_str (), WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
	if (session.h == nullptr && GetLastError () == ERROR_INVALID_PARAMETER)
		session.h = WinHttpOpen (ua.c_str (), WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
	if (session.h == nullptr) {
		outError = WinErrToUni (GetLastError ());
		return false;
	}

	WinHttpSetTimeouts (session.h, 10000, 10000, 15000, 30000);

	WinHttpHandle connect;
	connect.h = WinHttpConnect (session.h, uc.lpszHostName, uc.nPort, 0);
	if (connect.h == nullptr) {
		outError = WinErrToUni (GetLastError ());
		return false;
	}

	WinHttpHandle request;
	request.h = WinHttpOpenRequest (connect.h, L"GET", uc.lpszUrlPath, nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
	if (request.h == nullptr) {
		outError = WinErrToUni (GetLastError ());
		return false;
	}

	DWORD redirPolicy = WINHTTP_OPTION_REDIRECT_POLICY_DISALLOW_HTTPS_TO_HTTP;
	WinHttpSetOption (request.h, WINHTTP_OPTION_REDIRECT_POLICY, &redirPolicy, sizeof (redirPolicy));

	if (extraHeaders != nullptr && extraHeaders[0] != L'\0')
		WinHttpAddRequestHeaders (request.h, extraHeaders, static_cast<DWORD> (-1), WINHTTP_ADDREQ_FLAG_ADD);

	if (!WinHttpSendRequest (request.h, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
		!WinHttpReceiveResponse (request.h, nullptr))
	{
		outError = WinErrToUni (GetLastError ());
		return false;
	}

	DWORD statusSize = sizeof (outStatusCode);
	if (!WinHttpQueryHeaders (request.h, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
							  WINHTTP_HEADER_NAME_BY_INDEX, &outStatusCode, &statusSize, WINHTTP_NO_HEADER_INDEX))
	{
		outError = WinErrToUni (GetLastError ());
		return false;
	}

	if (outStatusCode != 200) {
		outError = GS::UniString::Printf ("HTTP %lu", (unsigned long) outStatusCode);
		return false;
	}

	for (;;) {
		DWORD avail = 0;
		if (!WinHttpQueryDataAvailable (request.h, &avail)) {
			outError = WinErrToUni (GetLastError ());
			return false;
		}
		if (avail == 0)
			break;
		if (outBody.size () + avail > maxBytes) {
			outError = GS::UniString ("Response exceeds size limit");
			return false;
		}
		const size_t oldSize = outBody.size ();
		outBody.resize (oldSize + avail);
		DWORD readBytes = 0;
		if (!WinHttpReadData (request.h, outBody.data () + oldSize, avail, &readBytes)) {
			outError = WinErrToUni (GetLastError ());
			return false;
		}
		outBody.resize (oldSize + readBytes);
	}
	return true;
}

// =============================================================================
// SHA-256 verification via Windows CNG (BCrypt)
// =============================================================================

static bool ComputeSha256Hex (const unsigned char* data, size_t len, std::string& outHex)
{
	outHex.clear ();
	BCRYPT_ALG_HANDLE hAlg = nullptr;
	BCRYPT_HASH_HANDLE hHash = nullptr;
	if (BCryptOpenAlgorithmProvider (&hAlg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) != 0)
		return false;

	DWORD objLen = 0, cbData = 0, hashLen = 0;
	bool ok = false;
	if (BCryptGetProperty (hAlg, BCRYPT_OBJECT_LENGTH, reinterpret_cast<PUCHAR> (&objLen), sizeof (objLen), &cbData, 0) == 0 &&
		BCryptGetProperty (hAlg, BCRYPT_HASH_LENGTH, reinterpret_cast<PUCHAR> (&hashLen), sizeof (hashLen), &cbData, 0) == 0 &&
		hashLen == 32)
	{
		std::vector<unsigned char> hashObj (objLen);
		std::vector<unsigned char> digest (hashLen);
		if (BCryptCreateHash (hAlg, &hHash, hashObj.data (), objLen, nullptr, 0, 0) == 0 &&
			BCryptHashData (hHash, const_cast<PUCHAR> (data), static_cast<ULONG> (len), 0) == 0 &&
			BCryptFinishHash (hHash, digest.data (), hashLen, 0) == 0)
		{
			static const char kHex[] = "0123456789abcdef";
			outHex.reserve (64);
			for (unsigned char b : digest) {
				outHex.push_back (kHex[(b >> 4) & 0x0F]);
				outHex.push_back (kHex[b & 0x0F]);
			}
			ok = true;
		}
	}

	if (hHash != nullptr)
		BCryptDestroyHash (hHash);
	BCryptCloseAlgorithmProvider (hAlg, 0);
	return ok;
}

// =============================================================================
// Self-path, backup cleanup, and self-replacement (direct or UAC)
// =============================================================================

static std::wstring GetCurrentModulePath ()
{
	HMODULE hMod = nullptr;
	if (!GetModuleHandleExW (
			GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
			reinterpret_cast<LPCWSTR> (&Do_CheckUpdates),
			&hMod))
	{
		return std::wstring ();
	}

	std::vector<wchar_t> buf (512, L'\0');
	for (;;) {
		DWORD copied = GetModuleFileNameW (hMod, buf.data (), static_cast<DWORD> (buf.size ()));
		if (copied == 0)
			return std::wstring ();
		if (copied < buf.size () - 1)
			return std::wstring (buf.data (), copied);
		if (buf.size () >= 32768)
			return std::wstring ();
		buf.resize (buf.size () * 2, L'\0');
	}
}

static bool WriteBytesToFileW (const std::wstring& path, const std::vector<unsigned char>& data, GS::UniString& outError)
{
	HANDLE hFile = CreateFileW (path.c_str (), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
	if (hFile == INVALID_HANDLE_VALUE) {
		outError = WinErrToUni (GetLastError ());
		return false;
	}

	size_t writtenTotal = 0;
	bool ok = true;
	while (writtenTotal < data.size ()) {
		const DWORD chunk = static_cast<DWORD> ((data.size () - writtenTotal > 0x1000000ULL)
												 ? 0x1000000ULL
												 : (data.size () - writtenTotal));
		DWORD written = 0;
		if (!WriteFile (hFile, data.data () + writtenTotal, chunk, &written, nullptr) || written == 0) {
			outError = WinErrToUni (GetLastError ());
			ok = false;
			break;
		}
		writtenTotal += written;
	}

	CloseHandle (hFile);
	if (!ok)
		DeleteFileW (path.c_str ());
	return ok;
}

static std::wstring EscapePsSingleQuoted (const std::wstring& s)
{
	std::wstring out;
	out.reserve (s.size () + 8);
	for (wchar_t c : s) {
		if (c == L'\'')
			out += L"''";
		else
			out.push_back (c);
	}
	return out;
}

static std::wstring Base64EncodeUtf16Le (const std::wstring& text)
{
	static_assert (sizeof (wchar_t) == 2, "Expected 16-bit wchar_t");
	const unsigned char* bytes = reinterpret_cast<const unsigned char*> (text.data ());
	const size_t len = text.size () * 2;
	static const wchar_t kTbl[] = L"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

	std::wstring out;
	out.reserve (((len + 2) / 3) * 4);
	for (size_t i = 0; i < len; i += 3) {
		uint32_t b0 = bytes[i];
		uint32_t b1 = (i + 1 < len) ? bytes[i + 1] : 0;
		uint32_t b2 = (i + 2 < len) ? bytes[i + 2] : 0;
		uint32_t triple = (b0 << 16) | (b1 << 8) | b2;
		out.push_back (kTbl[(triple >> 18) & 0x3F]);
		out.push_back (kTbl[(triple >> 12) & 0x3F]);
		out.push_back ((i + 1 < len) ? kTbl[(triple >> 6) & 0x3F] : L'=');
		out.push_back ((i + 2 < len) ? kTbl[triple & 0x3F] : L'=');
	}
	return out;
}

static std::wstring FindAvailableBakPath (const std::wstring& curPath)
{
	const std::wstring base = curPath + L".bak";
	if (GetFileAttributesW (base.c_str ()) == INVALID_FILE_ATTRIBUTES || DeleteFileW (base.c_str ()))
		return base;

	for (int i = 1; i <= 16; ++i) {
		std::wstring cand = base + L"." + std::to_wstring (i);
		if (GetFileAttributesW (cand.c_str ()) == INVALID_FILE_ATTRIBUTES || DeleteFileW (cand.c_str ()))
			return cand;
	}
	return base;
}

static bool ApplyApxUpdate (const std::wstring& curPath,
							const std::vector<unsigned char>& newBytes,
							bool& outCancelledByUser,
							GS::UniString& outError)
{
	outCancelledByUser = false;

	wchar_t tempDir[MAX_PATH] = {};
	DWORD tdLen = GetTempPathW (MAX_PATH, tempDir);
	if (tdLen == 0 || tdLen >= MAX_PATH) {
		outError = WinErrToUni (GetLastError ());
		return false;
	}

	const std::wstring tempNewPath = std::wstring (tempDir) + L"ProjectCleaner_update_" + std::to_wstring (GetCurrentProcessId ()) + L".apx";
	if (!WriteBytesToFileW (tempNewPath, newBytes, outError))
		return false;

	const std::wstring bakPath = FindAvailableBakPath (curPath);

	// 1. Try direct replacement in current security context (no UAC if folder is writable)
	if (MoveFileExW (curPath.c_str (), bakPath.c_str (), MOVEFILE_REPLACE_EXISTING)) {
		if (CopyFileW (tempNewPath.c_str (), curPath.c_str (), FALSE)) {
			DeleteFileW (tempNewPath.c_str ());
			return true;
		}
		DWORD copyErr = GetLastError ();
		MoveFileExW (bakPath.c_str (), curPath.c_str (), MOVEFILE_REPLACE_EXISTING);
		if (copyErr != ERROR_ACCESS_DENIED && copyErr != ERROR_PRIVILEGE_NOT_HELD) {
			DeleteFileW (tempNewPath.c_str ());
			outError = WinErrToUni (copyErr);
			return false;
		}
	} else {
		DWORD moveErr = GetLastError ();
		if (moveErr != ERROR_ACCESS_DENIED && moveErr != ERROR_PRIVILEGE_NOT_HELD) {
			DeleteFileW (tempNewPath.c_str ());
			outError = WinErrToUni (moveErr);
			return false;
		}
	}

	// 2. Elevated replacement (e.g. inside C:\Program Files\...)
	std::wstring script;
	script += L"$ErrorActionPreference = 'Stop'\n";
	script += L"$cur = '" + EscapePsSingleQuoted (curPath) + L"'\n";
	script += L"$bakBase = '" + EscapePsSingleQuoted (curPath + L".bak") + L"'\n";
	script += L"$new = '" + EscapePsSingleQuoted (tempNewPath) + L"'\n";
	script += L"$bak = $bakBase\n";
	script += L"for ($i = 0; $i -le 16; $i++) {\n";
	script += L"  $cand = if ($i -eq 0) { $bakBase } else { \"$bakBase.$i\" }\n";
	script += L"  if (-not (Test-Path -LiteralPath $cand)) { $bak = $cand; break }\n";
	script += L"  try { Remove-Item -LiteralPath $cand -Force; $bak = $cand; break } catch {}\n";
	script += L"}\n";
	script += L"Move-Item -LiteralPath $cur -Destination $bak -Force\n";
	script += L"try {\n";
	script += L"  Copy-Item -LiteralPath $new -Destination $cur -Force\n";
	script += L"} catch {\n";
	script += L"  Move-Item -LiteralPath $bak -Destination $cur -Force -ErrorAction SilentlyContinue\n";
	script += L"  throw\n";
	script += L"}\n";
	script += L"Remove-Item -LiteralPath $new -Force -ErrorAction SilentlyContinue\n";

	const std::wstring params = L"-NoProfile -NonInteractive -ExecutionPolicy Bypass -WindowStyle Hidden -EncodedCommand " + Base64EncodeUtf16Le (script);

	SHELLEXECUTEINFOW sei = {};
	sei.cbSize = sizeof (sei);
	sei.fMask = SEE_MASK_NOCLOSEPROCESS;
	sei.lpVerb = L"runas";
	sei.lpFile = L"powershell.exe";
	sei.lpParameters = params.c_str ();
	sei.nShow = SW_HIDE;

	if (!ShellExecuteExW (&sei)) {
		DWORD shErr = GetLastError ();
		DeleteFileW (tempNewPath.c_str ());
		if (shErr == ERROR_CANCELLED)
			outCancelledByUser = true;
		else
			outError = WinErrToUni (shErr);
		return false;
	}

	bool elevatedOk = false;
	if (sei.hProcess != nullptr) {
		DWORD waitRes = WaitForSingleObject (sei.hProcess, 30000);
		DWORD exitCode = 1;
		if (waitRes == WAIT_OBJECT_0 && GetExitCodeProcess (sei.hProcess, &exitCode) && exitCode == 0) {
			elevatedOk = true;
		} else {
			outError = (waitRes == WAIT_TIMEOUT)
				? GS::UniString ("Timeout")
				: GS::UniString::Printf ("Exit code %lu", (unsigned long) exitCode);
		}
		CloseHandle (sei.hProcess);
	}
	DeleteFileW (tempNewPath.c_str ());
	return elevatedOk;
}

} // namespace

void CleanupOldUpdateBackup (void)
{
	const std::wstring curPath = GetCurrentModulePath ();
	if (curPath.empty ())
		return;

	const size_t slashPos = curPath.find_last_of (L"\\/");
	if (slashPos == std::wstring::npos)
		return;

	const std::wstring dir = curPath.substr (0, slashPos + 1);
	const std::wstring pattern = curPath + L".bak*";

	WIN32_FIND_DATAW fd = {};
	HANDLE hFind = FindFirstFileW (pattern.c_str (), &fd);
	if (hFind == INVALID_HANDLE_VALUE)
		return;

	do {
		if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0) {
			const std::wstring fullBak = dir + fd.cFileName;
			DeleteFileW (fullBak.c_str ());
		}
	} while (FindNextFileW (hFind, &fd));

	FindClose (hFind);
}

GSErrCode Do_CheckUpdates (void)
{
	const GS::UniString title = GetResStr (RS_UPD_TITLE);
	const std::wstring apiUrl = std::wstring (L"https://api.github.com/repos/") + PC_GITHUB_OWNER + L"/" + PC_GITHUB_REPO + L"/releases/latest";

	std::vector<unsigned char> jsonBytes;
	DWORD statusCode = 0;
	GS::UniString httpErr;
	if (!HttpGetHttps (apiUrl, L"Accept: application/vnd.github+json\r\nX-GitHub-Api-Version: 2022-11-28\r\n",
					   1024 * 1024, jsonBytes, statusCode, httpErr))
	{
		DGAlert (DG_ERROR, title, FormatAlertSafe (GetResStr (RS_UPD_NET_ERR) + httpErr), GS::UniString (), "OK");
		return NoError;
	}

	JsonValue root;
	JsonParser parser (reinterpret_cast<const char*> (jsonBytes.data ()), jsonBytes.size ());
	if (!parser.Parse (root) || root.type != JsonValue::Object) {
		DGAlert (DG_ERROR, title, FormatAlertSafe (GetResStr (RS_UPD_PARSE_ERR)), GS::UniString (), "OK");
		return NoError;
	}

	const JsonValue* tagVal = root.Get ("tag_name");
	const JsonValue* assetsVal = root.Get ("assets");
	if (tagVal == nullptr || tagVal->type != JsonValue::String || assetsVal == nullptr || assetsVal->type != JsonValue::Array) {
		DGAlert (DG_ERROR, title, FormatAlertSafe (GetResStr (RS_UPD_PARSE_ERR)), GS::UniString (), "OK");
		return NoError;
	}

	const SemVer currentVer = ParseSemVer (PC_VERSION_STR);
	const SemVer remoteVer = ParseSemVer (tagVal->strVal);
	if (!currentVer.valid || !remoteVer.valid) {
		DGAlert (DG_ERROR, title, FormatAlertSafe (GetResStr (RS_UPD_PARSE_ERR)), GS::UniString (), "OK");
		return NoError;
	}

	const GS::UniString remoteTagUni = Utf8ToUni (tagVal->strVal);
	if (CompareSemVer (remoteVer, currentVer) <= 0) {
		GS::UniString msg = GetResStr (RS_UPD_UP_TO_DATE) + GS::UniString (PC_VERSION_STR)
			+ "\n" + GetResStr (RS_UPD_LATEST_VER) + remoteTagUni;
		DGAlert (DG_INFORMATION, title, FormatAlertSafe (msg), GS::UniString (), "OK");
		return NoError;
	}

	// Find matching asset for current ArchiCAD version
	std::string downloadUrl;
	std::string expectedSha256;
	uint64_t expectedSize = 0;
	for (const JsonValue& asset : assetsVal->arrVal) {
		if (asset.type != JsonValue::Object)
			continue;
		const JsonValue* nameVal = asset.Get ("name");
		const JsonValue* urlVal = asset.Get ("browser_download_url");
		if (nameVal == nullptr || nameVal->type != JsonValue::String ||
			urlVal == nullptr || urlVal->type != JsonValue::String)
		{
			continue;
		}
		if (nameVal->strVal == PC_RELEASE_ASSET_NAME) {
			downloadUrl = urlVal->strVal;
			const JsonValue* sizeVal = asset.Get ("size");
			if (sizeVal != nullptr && sizeVal->type == JsonValue::Number)
				expectedSize = sizeVal->uintVal;
			const JsonValue* digestVal = asset.Get ("digest");
			if (digestVal != nullptr && digestVal->type == JsonValue::String &&
				digestVal->strVal.compare (0, 7, "sha256:") == 0)
			{
				expectedSha256 = digestVal->strVal.substr (7);
				for (char& ch : expectedSha256)
					ch = static_cast<char> (std::tolower (static_cast<unsigned char> (ch)));
			}
			break;
		}
	}

	if (downloadUrl.empty ()) {
		GS::UniString msg = GetResStr (RS_UPD_NO_ASSET) + GS::UniString (PC_RELEASE_ASSET_NAME);
		DGAlert (DG_WARNING, title, FormatAlertSafe (msg), GS::UniString (), "OK");
		return NoError;
	}

	// Build confirmation prompt
	GS::UniString prompt = GetResStr (RS_UPD_AVAILABLE) + "\n\n";
	prompt += GetResStr (RS_UPD_CUR_VER) + "v" + GS::UniString (PC_VERSION_STR) + "\n";
	prompt += GetResStr (RS_UPD_NEW_VER) + remoteTagUni + "\n";
	prompt += GetResStr (RS_UPD_FILE) + GS::UniString (PC_RELEASE_ASSET_NAME);
	if (expectedSize > 0)
		prompt += GS::UniString::Printf (" (%lu КБ)", (unsigned long) ((expectedSize + 1023) / 1024));

	const JsonValue* bodyVal = root.Get ("body");
	if (bodyVal != nullptr && bodyVal->type == JsonValue::String && !bodyVal->strVal.empty ()) {
		GS::UniString notes = Utf8ToUni (bodyVal->strVal);
		notes.Trim ();
		if (notes.GetLength () > 500) {
			notes = notes.GetPrefix (500);
			notes.Append ("...");
		}
		if (!notes.IsEmpty ()) {
			prompt += "\n\n" + GetResStr (RS_UPD_NOTES) + notes;
		}
	}

	short btn = DGAlert (DG_INFORMATION,
						 title,
						 FormatAlertSafe (prompt),
						 GS::UniString (),
						 GetResStr (RS_UPD_BTN_UPDATE),
						 GetResStr (RS_CANCEL_BUTTON));
	if (btn != 1)
		return NoError;

	// Download .apx binary
	std::vector<unsigned char> apxBytes;
	if (!HttpGetHttps (Utf8ToWide (downloadUrl), nullptr, 50 * 1024 * 1024, apxBytes, statusCode, httpErr)) {
		DGAlert (DG_ERROR, title, FormatAlertSafe (GetResStr (RS_UPD_DL_ERR) + httpErr), GS::UniString (), "OK");
		return NoError;
	}

	// Verify PE header, size, and SHA-256 digest
	bool validBin = (apxBytes.size () >= 4096 && apxBytes[0] == 'M' && apxBytes[1] == 'Z');
	if (validBin && expectedSize > 0 && apxBytes.size () != expectedSize)
		validBin = false;
	if (validBin && !expectedSha256.empty ()) {
		std::string actualSha;
		if (!ComputeSha256Hex (apxBytes.data (), apxBytes.size (), actualSha) || actualSha != expectedSha256)
			validBin = false;
	}
	if (!validBin) {
		DGAlert (DG_ERROR, title, FormatAlertSafe (GetResStr (RS_UPD_VERIFY_ERR)), GS::UniString (), "OK");
		return NoError;
	}

	const std::wstring curPath = GetCurrentModulePath ();
	if (curPath.empty ()) {
		DGAlert (DG_ERROR, title, FormatAlertSafe (GetResStr (RS_UPD_APPLY_ERR) + "GetModuleFileNameW failed"), GS::UniString (), "OK");
		return NoError;
	}

	bool cancelled = false;
	GS::UniString applyErr;
	if (!ApplyApxUpdate (curPath, apxBytes, cancelled, applyErr)) {
		if (cancelled) {
			DGAlert (DG_WARNING, title, FormatAlertSafe (GetResStr (RS_UPD_UAC_CANCELLED)), GS::UniString (), "OK");
		} else {
			DGAlert (DG_ERROR, title, FormatAlertSafe (GetResStr (RS_UPD_APPLY_ERR) + applyErr), GS::UniString (), "OK");
		}
		return NoError;
	}

	GS::UniString doneMsg = GetResStr (RS_UPD_DONE_PREFIX) + remoteTagUni + GetResStr (RS_UPD_DONE_SUFFIX);
	DGAlert (DG_INFORMATION, title, FormatAlertSafe (doneMsg), GS::UniString (), "OK");
	return NoError;
}
