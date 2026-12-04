#pragma once

#define PC_VERSION_MAJOR	1
#define PC_VERSION_MINOR	8
#define PC_VERSION_PATCH	4
#define PC_VERSION_STR		"1.8.4"
#define PC_VERSION_WSTR		L"1.8.4"

#define PC_GITHUB_OWNER		L"Sviridov001"
#define PC_GITHUB_REPO		L"ProjectCleaner"

#if defined (ServerMainVers_2800)
#define PC_RELEASE_ASSET_NAME	"ProjectCleaner_AC28.apx"
#else
#define PC_RELEASE_ASSET_NAME	"ProjectCleaner_AC26.apx"
#endif
