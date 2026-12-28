#include <StarfieldDualSense/SettingsService.h>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>

int main()
{
    namespace fs = std::filesystem;
    int failures = 0;
    const auto check = [&](bool ok, const char* name) {
        std::cout << (ok ? "PASS " : "FAIL ") << name << '\n';
        if (!ok) ++failures;
    };

    for (const auto* text : {"", "DebugLogging = true\n", "# KeepLogHistory = true\n",
                            "KeepLogHistory = invalid", "KeepLogHistory = \"true\"",
                            "[[CustomWeapons]]\nKeepLogHistory = true",
                            "[Other]\nKeepLogHistory = true"}) {
        check(sds::loadConfig(text).logBackupCount() == 0, "no root opt-in means overwrite");
    }
    for (const auto* debug : {"true", "false"}) {
        const std::string base = std::string("\xEF\xBB\xBF") + "DebugLogging = " + debug + "\r\n";
        const auto on = sds::loadConfig(base + " KeepLogHistory = true  # opt in\r\n");
        const auto off = sds::loadConfig(base + "KeepLogHistory = false\r\n");
        check(on.logBackupCount() == 10 && off.logBackupCount() == 0 &&
              on.debugLogging == off.debugLogging && (on.debugLogging == (std::string(debug) == "true")),
              "debug verbosity and log history are independent");
    }

    const auto path = fs::temp_directory_path() /
        ("sad-log-history-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".toml");
    auto read = [&]() {
        std::ifstream f(path, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
    };
    const std::string weapons = "[[CustomWeapons]]\r\nEditorID = \"TestRifle\"\r\nKeepLogHistory = false # nested\r\n";
    {
        std::ofstream file(path, std::ios::binary);
        file << "\xEF\xBB\xBF" "DebugLogging = true # detail\r\nFutureOption = 17\r\n" << weapons;
    }
    sds::SettingsService first(path);
    check(first.load() && !first.current().keepLogHistory && !first.restartRequired(), "legacy TOML opens with history off");
    check(first.setBool("KeepLogHistory", true) && first.restartRequired() && first.save(), "enable and persist for next launch");
    const auto saved = read();
    check(saved.starts_with("\xEF\xBB\xBF" "DebugLogging = true # detail\r\nKeepLogHistory = true\r\nFutureOption = 17\r\n") &&
          saved.find(weapons) != std::string::npos, "root placement, BOM, line endings, unknown values and weapon keys survive");
    check(first.reload() && first.current().keepLogHistory && first.restartRequired(), "reloading TOML does not restart the logger");
    check(first.setBool("KeepLogHistory", false) && !first.restartRequired(), "undo clears the pending history change");

    sds::SettingsService next(path);
    check(next.load() && next.current().logBackupCount() == 10 && !next.restartRequired(), "next launch uses history");
    check(next.setBool("DebugLogging", false) && next.save() && next.save(), "independent debug edits and repeated saves");
    const auto twice = read();
    check(twice.find("KeepLogHistory = true") == twice.rfind("KeepLogHistory = true") &&
          sds::loadConfig(twice).logBackupCount() == 10 && !sds::loadConfig(twice).debugLogging,
          "one root setting survives repeated saves");
    next.resetToDefaults();
    check(next.restartRequired() && next.save() && sds::loadConfig(read()).logBackupCount() == 0,
          "reset requests overwrite at the next launch");
    {
        std::ofstream file(path, std::ios::binary);
        file << "KeepLogHistory = true # keep comment\nKeepLogHistory = true\n";
    }
    sds::SettingsService duplicates(path);
    check(duplicates.load() && duplicates.setBool("KeepLogHistory", false) && duplicates.save() &&
          read().starts_with("KeepLogHistory = false # keep comment\n") &&
          read().find("KeepLogHistory = true") == std::string::npos, "deduplicate history, retain inline comment");
    fs::remove(path);
    sds::SettingsService fresh(path);
    check(fresh.save() && read().find("DebugLogging = false\nKeepLogHistory = false\n") != std::string::npos,
          "fresh config serializes both defaults together");
    fs::remove(path);
    return failures == 0 ? 0 : 1;
}
