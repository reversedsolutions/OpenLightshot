#include <atlbase.h>
#include <atlapp.h>
#include <atlstr.h>
#include <shlwapi.h>
#include <stdlib.h>

#pragma comment(lib, "shlwapi.lib")
#pragma comment(lib, "comctl32.lib")

WTL::CAppModule _Module;

namespace
{

ATL::CStringW GetModuleFullPath()
{
    ATL::CStringW path;
    ::GetModuleFileNameW(nullptr, path.GetBuffer(MAX_PATH), MAX_PATH);
    path.ReleaseBuffer();
    return path;
}

ATL::CStringW GetModuleFileNameOnly()
{
    ATL::CStringW fullPath = GetModuleFullPath();
    return ATL::CStringW(::PathFindFileNameW(fullPath));
}

ATL::CStringW GetModuleDirectory()
{
    ATL::CStringW dir = GetModuleFullPath();
    ::PathRemoveFileSpecW(dir.GetBuffer(MAX_PATH));
    dir.ReleaseBuffer();
    return dir;
}

ATL::CStringW GetParentDirectory(ATL::CStringW path)
{
    ATL::CStringW dir = path;
    ::PathRemoveFileSpecW(dir.GetBuffer(MAX_PATH));
    dir.ReleaseBuffer();
    return dir;
}

ATL::CStringW GetTempDirectory()
{
    ATL::CStringW result;
    WCHAR buffer[MAX_PATH + 2] = {};
    if (::GetTempPathW(MAX_PATH, buffer) != 0)
    {
        result = buffer;
    }
    return result;
}

ATL::CStringW GetTempFilePath(ATL::CStringW fileName)
{
    ATL::CStringW temporaryDirectory = GetTempDirectory();
    ::PathAddBackslashW(temporaryDirectory.GetBuffer(MAX_PATH));
    temporaryDirectory.ReleaseBuffer();
    temporaryDirectory += fileName;
    return temporaryDirectory;
}

BOOL LaunchProcessAsync(ATL::CStringW executablePath, ATL::CStringW arguments)
{
    ATL::CStringW commandLineString;
    commandLineString.Format(L"\"%s\" %s", executablePath.GetString(), arguments.GetString());

    ATL::CStringW workingDirectory = GetParentDirectory(executablePath);

    STARTUPINFOW startupInfo = {};
    startupInfo.cb = sizeof(startupInfo);
    PROCESS_INFORMATION processInfo = {};

    return ::CreateProcessW(
        executablePath.GetBuffer(),
        commandLineString.GetBuffer(),
        nullptr,
        nullptr,
        FALSE,
        0,
        nullptr,
        workingDirectory.GetString(),
        &startupInfo,
        &processInfo);
}

BOOL LaunchProcessWait(ATL::CStringW executablePath, ATL::CStringW arguments)
{
    ATL::CStringW commandLineString;
    commandLineString.Format(L"\"%s\" %s", executablePath.GetString(), arguments.GetString());

    ATL::CStringW workingDirectory = GetParentDirectory(executablePath);

    STARTUPINFOW startupInfo = {};
    startupInfo.cb = sizeof(startupInfo);
    PROCESS_INFORMATION processInfo = {};

    BOOL succeeded = ::CreateProcessW(
        executablePath.GetBuffer(),
        commandLineString.GetBuffer(),
        nullptr,
        nullptr,
        FALSE,
        0,
        nullptr,
        workingDirectory.GetString(),
        &startupInfo,
        &processInfo);

    ::WaitForSingleObject(processInfo.hProcess, INFINITE);
    ::CloseHandle(processInfo.hProcess);
    ::CloseHandle(processInfo.hThread);
    return succeeded;
}

bool FileExists(LPCWSTR path)
{
    return ::GetFileAttributesW(path) != INVALID_FILE_ATTRIBUTES;
}

int CompareVersionStrings(ATL::CStringW leftVersion, ATL::CStringW rightVersion)
{
    int leftPosition = 0;
    int rightPosition = 0;

    for (;;)
    {
        ATL::CStringW leftToken = leftVersion.Tokenize(L".", leftPosition);
        ATL::CStringW rightToken = rightVersion.Tokenize(L".", rightPosition);

        int leftNumber = _wtoi(leftToken.GetString());
        int rightNumber = _wtoi(rightToken.GetString());

        if (leftNumber > rightNumber)
        {
            return 1;
        }
        if (leftNumber < rightNumber)
        {
            return -1;
        }
        if (leftToken.Compare(L"") == 0 || rightToken.Compare(L"") == 0)
        {
            return 0;
        }
    }
}

bool IsVersionLess(ATL::CStringW leftVersion, ATL::CStringW rightVersion)
{
    return CompareVersionStrings(leftVersion, rightVersion) == -1;
}

bool IsVersionGreater(ATL::CStringW leftVersion, ATL::CStringW rightVersion)
{
    return CompareVersionStrings(leftVersion, rightVersion) == 1;
}

bool IsVersionEqual(ATL::CStringW leftVersion, ATL::CStringW rightVersion)
{
    return CompareVersionStrings(leftVersion, rightVersion) == 0;
}

ATL::CStringW FindLatestVersionDirectory()
{
    ATL::CStringW bestVersion(L"0.0.0.0");
    ATL::CStringW baseDirectory = GetModuleDirectory();

    WIN32_FIND_DATAW findData = {};
    ATL::CStringW searchPattern = baseDirectory + L"\\*";
    HANDLE findHandle = ::FindFirstFileW(searchPattern.GetString(), &findData);
    BOOL hasNextFile = (findHandle != INVALID_HANDLE_VALUE);

    while (hasNextFile)
    {
        if ((findData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0)
        {
            if (IsVersionLess(bestVersion, ATL::CStringW(findData.cFileName)))
            {
                bestVersion = findData.cFileName;
            }
        }
        hasNextFile = ::FindNextFileW(findHandle, &findData);
    }

    ::FindClose(findHandle);
    return baseDirectory + L"\\" + bestVersion;
}

int Run(LPTSTR commandLine)
{
    ATL::CStringW latestDirectory = FindLatestVersionDirectory();
    ATL::CStringW executableName = GetModuleFileNameOnly();
    ATL::CStringW targetExecutable = latestDirectory + L"\\" + executableName;

    LaunchProcessAsync(targetExecutable, ATL::CStringW(commandLine));
    return 0;
}

}

int WINAPI _tWinMain(HINSTANCE hInstance, HINSTANCE , LPTSTR commandLine, int )
{
    ::CoInitialize(nullptr);
    ::DefWindowProcW(nullptr, 0, 0, 0);

    WTL::AtlInitCommonControls(ICC_BAR_CLASSES);

    _Module.Init(nullptr, hInstance);
    int returnValue = Run(commandLine);
    _Module.Term();

    ::CoUninitialize();
    return returnValue;
}
