#include "LibraryBackup.hpp"
#include <cstdio>

#define CHECK(expr) do { if (!(expr)) { std::printf ("Failure at line %d: %s\n", __LINE__, #expr); return 1; } } while (false)

static bool WriteSample (const IO::Location& path, char fill)
{
	IO::File file (path, IO::File::Create);
	if (file.GetStatus () != NoError || file.Open (IO::File::WriteEmptyMode) != NoError) return false;
	std::vector<char> bytes (140001, fill);
	bytes[65536] = 0;
	return file.WriteBin (bytes.data (), static_cast<USize> (bytes.size ())) == NoError && file.Close () == NoError;
}

int main (int argc, char** argv)
{
	using namespace PC::LibraryBackup;
	CHECK (FromButton (0) == Action::Cancel && FromButton (2) == Action::Cancel);
	CHECK (FromButton (1) == Action::Backup && FromButton (3) == Action::Delete);
	CHECK (argc == 2);
	IO::Location base;
	CHECK (NewFolder (IO::Location (argv[1]), base));
	const IO::Location root (base, IO::Name ("Embedded"));
	const IO::Name doors (GS::UniString (u8"Двери", CC_UTF8));
	const IO::Location a (root, doors), b (IO::Location (root, IO::Name ("B")), IO::Name ("Nested"));
	CHECK (IO::fileSystem.CreateFolderTree (a) == NoError);
	CHECK (IO::fileSystem.CreateFolderTree (b) == NoError);
	const IO::Name file (GS::UniString (u8"Тест 01.gsm", CC_UTF8));
	const IO::Location one (a, file), two (b, file), three (a, IO::Name ("Test.gsm"));
	CHECK (WriteSample (one, 'X') && WriteSample (two, 'Y') && WriteSample (three, 'Z'));
	GS::Array<IO::Location> sources { one, two, three };
	Result first, second;
	CHECK (Create (root, base, sources, first));
	const IO::Location copied (IO::Location (first.folder, doors), file);
	CHECK (Transfer (one, copied, true));
	CHECK (Transfer (two, IO::Location (IO::Location (IO::Location (first.folder, IO::Name ("B")), IO::Name ("Nested")), file), true));
	CHECK (!Transfer (two, copied, true));
	CHECK (Create (root, base, sources, second) && second.folder != first.folder);
	CHECK (!Create (root, root, sources, second));
	CHECK (!Create (root, a, sources, second));
	CHECK (!Create (root, base, { one, one }, second) && second.failedIndex == 1);
	CHECK (!Create (root, base, { one, copied }, second) && second.failedIndex == 1);
	CHECK (!Create (root, base, { one, IO::Location (b, IO::Name ("missing.gsm")) }, second));
	CHECK (second.failedIndex == 1 && Transfer (one, copied, true));
	const IO::Location empty (root, IO::Name ("empty.gsm"));
	CHECK (IO::fileSystem.CreateFile (empty) == NoError);
	CHECK (!Create (root, base, { empty }, second) && second.failedIndex == 0);
	CHECK (!Create (root, base, {}, second));
	CHECK (WriteSample (copied, 'Q') && !Transfer (one, copied, true));
	return 0;
}
