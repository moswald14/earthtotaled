#define NOMINMAX
#include <windows.h>
#include <shlobj.h>
#include <filesystem>
#include <string>
#include <vector>
#include <stdexcept>

namespace fs = std::filesystem;
#if defined(ET_INFESTED_WORLD)
static constexpr wchar_t ProfileDirectory[] = L"EARTHtotaled-InfestedWorldBeta";
#elif defined(ET_FIRST_WATERSHED)
static constexpr wchar_t ProfileDirectory[] = L"EARTHtotaled-FirstWatershedBeta";
#else
static constexpr wchar_t ProfileDirectory[] = L"EARTHtotaled-WorldArchiveBeta";
#endif

static void PrepareProfile(const fs::path& stable, const fs::path& profile)
{
    if (fs::exists(profile)) return;
    fs::create_directories(profile.parent_path());
    GUID id{};
    if (FAILED(CoCreateGuid(&id))) throw std::runtime_error("profile ID");
    wchar_t uniqueName[40]{};
    StringFromGUID2(id, uniqueName, 40);
    const fs::path staging = profile.parent_path() / uniqueName;
    const auto target = staging / L"Saved" / L"SaveGames";
    fs::create_directories(target);
    try {
        if (fs::is_directory(stable)) {
            for (const auto& entry : fs::directory_iterator(stable)) {
                if (entry.is_regular_file() && !entry.is_symlink() && entry.path().extension() == L".sav")
                    fs::copy_file(entry.path(), target / entry.path().filename());
            }
        }
        // Publish the complete profile once. A second concurrent launcher uses the winner.
        std::error_code ec;
        fs::rename(staging, profile, ec);
        if (ec && !fs::exists(profile)) throw fs::filesystem_error("initialize beta", ec);
    } catch (...) {
        std::error_code ignored;
        fs::remove_all(staging, ignored);
        throw;
    }
    std::error_code ignored;
    fs::remove_all(staging, ignored);
}

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int)
{
    try {
        wchar_t executable[32768]{};
        if (!GetModuleFileNameW(nullptr, executable, 32768)) return 1;
        const fs::path game = fs::path(executable).parent_path() / L"Windows" / L"EARTHtotaled.exe";
        if (!fs::is_regular_file(game)) {
            MessageBoxW(nullptr, L"Extract the entire beta ZIP, then open Play EARTHtotaled Beta again.", L"EARTHtotaled", MB_ICONINFORMATION);
            return 2;
        }
        PWSTR known = nullptr;
        if (FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &known))) return 3;
        const fs::path local(known);
        CoTaskMemFree(known);
        const fs::path profile = local / ProfileDirectory / L"Profile";
        PrepareProfile(local / L"EARTHtotaled" / L"Saved" / L"SaveGames", profile);
        std::wstring command = L"\"" + game.wstring() + L"\" -fullscreen -UserDir=\"" + profile.wstring() + L"\"";
        STARTUPINFOW startup{};
        startup.cb = sizeof(startup);
        PROCESS_INFORMATION process{};
        if (!CreateProcessW(game.c_str(), command.data(), nullptr, nullptr, FALSE, 0, nullptr, game.parent_path().c_str(), &startup, &process))
            throw std::runtime_error("launch");
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
        return 0;
    } catch (...) {
        MessageBoxW(nullptr, L"Could not prepare the beta profile or start the game. Check free space and retry.", L"EARTHtotaled", MB_ICONERROR);
        return 4;
    }
}
