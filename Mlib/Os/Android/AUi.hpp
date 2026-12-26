#pragma once
#include <Mlib/Os/Android/JNIHelper.h>
#include <Mlib/Strings/Utf8_Path.hpp>
#include <iostream>
#include <memory>
#include <string>

struct android_app;

namespace Mlib {

// From: https://developer.android.com/reference/android/content/pm/ActivityInfo#SCREEN_ORIENTATION_UNSPECIFIED
enum class ScreenOrientation {
    SCREEN_ORIENTATION_LANDSCAPE = 0,
    SCREEN_ORIENTATION_PORTRAIT = 1
};

class AUi {
public:
    static void ShowMessage(
        const std::string& title,
        const std::string& message);
    static std::unique_ptr<std::istream> OpenFile(
        const Utf8Path& filename,
        std::ios_base::openmode mode,
        FileStorageLocationTypes storage_types);
    static std::vector<std::byte> ReadFile(
        const Utf8Path& filename,
        FileStorageLocationTypes storage_types);
    static bool PathExists(
        const Utf8Path& path,
        FileStorageLocationTypes storage_types);
    static ndk_helper::DirectoryIterator ListDir(const Utf8Path& dirname);
    static std::string GetFilesDir(FileStorageLocationTypes storage_type);
    static std::string GetFlavor();
    static void SetRequestedScreenOrientation(ScreenOrientation orientation);
    static void RequestReadExternalStoragePermission();
    static void SetThreadName(const std::string& name);
};

}
