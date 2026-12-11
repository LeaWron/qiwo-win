#pragma once

#include <windows.h>

// A deployer command and its nested operation may acquire on the same thread.
class DeployerMutex {
 public:
  DeployerMutex() : handle_(CreateMutexW(nullptr, FALSE, L"QiwoDeployerMutex")) {
    if (handle_) result_ = WaitForSingleObject(handle_, 0);
  }
  ~DeployerMutex() { Close(); }
  DeployerMutex(const DeployerMutex&) = delete;
  DeployerMutex& operator=(const DeployerMutex&) = delete;

  bool acquired() const {
    return result_ == WAIT_OBJECT_0 || result_ == WAIT_ABANDONED;
  }
  bool busy() const { return result_ == WAIT_TIMEOUT; }
  void Close() {
    if (!handle_) return;
    if (acquired()) ReleaseMutex(handle_);
    CloseHandle(handle_);
    handle_ = nullptr;
  }

 private:
  HANDLE handle_;
  DWORD result_ = WAIT_FAILED;
};
