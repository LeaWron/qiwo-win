#include "stdafx.h"
#include <WeaselIPC.h>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace {
using Clock = std::chrono::steady_clock;
void require(bool ok, const char* message) { if (!ok) throw std::runtime_error(message); }
std::string phase(const std::filesystem::path& root) {
  const auto path = root / ".qiwo-sync" / "native-task.json";
  HANDLE file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                           nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (file == INVALID_HANDLE_VALUE) return {};
  char buffer[8192]; DWORD size = 0;
  ReadFile(file, buffer, sizeof(buffer), &size, nullptr); CloseHandle(file);
  return std::string(buffer, size);
}
void waitPhase(const std::filesystem::path& root, const char* wanted) {
  const auto deadline = Clock::now() + std::chrono::seconds(90);
  const std::string token = std::string("\"phase\":\"") + wanted + "\"";
  while (Clock::now() < deadline) {
    if (phase(root).find(token) != std::string::npos) return;
    Sleep(100);
  }
  throw std::runtime_error(std::string("Native phase not reached: ") + wanted + ": " + phase(root));
}
std::wstring key(weasel::Client& client, unsigned code) {
  client.StartSession();
  const auto started = Clock::now();
  client.ProcessKeyEvent(weasel::KeyEvent(code, 0));
  const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - started).count();
  require(elapsed < 1000, "A key request blocked for one second or longer");
  std::wstring response;
  client.GetResponseData([&](LPWSTR buffer, DWORD) {
    response.assign(buffer, wcsnlen(buffer, WEASEL_IPC_BUFFER_LENGTH)); return true;
  });
  return response;
}
HANDLE launch(const std::filesystem::path& program, const wchar_t* argument) {
  std::wstring command = L"\"" + program.wstring() + L"\" " + argument;
  std::vector<wchar_t> buffer(command.begin(), command.end());buffer.push_back(0);
  STARTUPINFOW startup{}; startup.cb = sizeof(startup);
  PROCESS_INFORMATION process{};
  require(CreateProcessW(nullptr, buffer.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW,
                         nullptr, nullptr, &startup, &process) != 0, "Cannot launch native deployer");
  CloseHandle(process.hThread);return process.hProcess;
}
void completed(HANDLE process) {
  require(WaitForSingleObject(process, 90000) == WAIT_OBJECT_0, "Native task did not finish");
  DWORD result = 1;GetExitCodeProcess(process, &result);CloseHandle(process);
  require(result == 0, "Native task failed");
}
}

int safe_sync_smoke_main(const wchar_t* user_dir, const wchar_t* deployer) {
  try {
    const std::filesystem::path root(user_dir);
    weasel::Client client;
    require(client.Connect(), "Native server not running");
    require(client.SyncControl(0) == 0x51535732, "Safe sync capability unavailable");
    key(client, 'x');
    Sleep(5200);
    require(client.SyncControl(1) == 0, "Composition was discarded to start synchronization");
    key(client, ibus::Keycode::Escape);
    require(client.SyncControl(1) == 0, "Five-second input activity buffer was ignored");
    for (const char c : std::string("yuanshici")) key(client, c);
    auto commit = key(client, ' ');
    require(commit.find(L"原始词") != std::wstring::npos, "Fixture dictionary is not usable");
    Sleep(5200);
    require(client.SyncControl(8) == 2, "Native export did not start after input became idle");
    // Export/import wait happens off the IPC mutex; even a live worker must reply.
    const auto deadline = Clock::now() + std::chrono::seconds(60);
    while (client.SyncControl(2) == 2 && Clock::now() < deadline) {
      const auto started = Clock::now();client.Echo();
      require(Clock::now() - started < std::chrono::seconds(1), "Maintenance blocked IPC");Sleep(50);
    }
    require(client.SyncControl(2) == 1, "Export did not report actual completion");
    require(client.SyncControl(9) == 0, "Export-only operation imported cached dictionaries");
    const auto schema = root / "build" / "qiwo_sync_test.schema.yaml";
    const auto before = std::filesystem::last_write_time(schema);
    auto child = launch(deployer, L"/sync");
    waitPhase(root, "network");
    // The loopback server delays requests so this composition is created while
    // network I/O is in progress, and remains intact across the phase boundary.
    key(client, 'x');
    for (int i = 0; i < 20; ++i) {
      const auto started = Clock::now();client.Echo();
      require(Clock::now() - started < std::chrono::seconds(1), "Network I/O blocked IPC");Sleep(100);
    }
    waitPhase(root, "waiting-merge");
    Sleep(5200);
    require(phase(root).find("\"phase\":\"waiting-merge\"") != std::string::npos,
            "Import started with an uncommitted composition");
    key(client, ibus::Keycode::Escape); // explicit user action in the fixture
    completed(child);
    require(std::filesystem::last_write_time(schema) == before, "Sync performed a full deployment");
    for (const char c : std::string("xinci")) key(client, c);
    commit = key(client, ' ');
    require(commit.find(L"新词") != std::wstring::npos, "Merged learning word is not usable");
    const auto merge_count = client.SyncControl(9);
    const auto exports = client.SyncControl(10);
    completed(launch(deployer, L"/sync"));
    require(client.SyncControl(9) == merge_count, "Unchanged/upload-only sync imported dictionaries");
    require(client.SyncControl(10) == exports + 1, "Unchanged sync skipped own dictionary export");
    require(std::filesystem::last_write_time(schema) == before, "Unchanged sync performed full deployment");
    std::cout << "PASS: composition preserved; 5-second idle buffer; responsive IPC during slow network; "
                 "real import completion; merged word usable; zero full deployment" << std::endl;
    return 0;
  } catch (const std::exception& e) { std::cerr << e.what() << std::endl;return 1; }
}
