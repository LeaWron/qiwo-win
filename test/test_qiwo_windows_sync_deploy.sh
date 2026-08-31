#!/usr/bin/env bash
set -euo pipefail

root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
configurator="$root/WeaselDeployer/Configurator.cpp"
deployer="$root/WeaselDeployer/WeaselDeployer.cpp"
server_app="$root/WeaselServer/WeaselServerApp.cpp"

for file in "$configurator" "$deployer" "$server_app"; do
  [[ -f "$file" ]] || {
    echo "Missing expected Qiwo Windows sync source file: $file" >&2
    exit 1
  }
done

sync_user_data_block="$(awk '
  /int Configurator::SyncUserData\(\)/ { capture = 1 }
  capture && /int Configurator::SyncUserDict\(\)/ { exit }
  capture { print }
' "$configurator")"

sync_user_dict_block="$(awk '
  /int Configurator::SyncUserDict\(\)/ { capture = 1 }
  capture && /int Configurator::SyncSettings\(\)/ { exit }
  capture { print }
' "$configurator")"

grep -q 'RunRimeSyncUserData' "$configurator" || {
  echo "Configurator must check and log Rime sync_user_data results" >&2
  exit 1
}

grep -q 'RunRimeDeploy' "$configurator" || {
  echo "Configurator must check and log Rime deploy results" >&2
  exit 1
}

grep -q 'RunRimeDeployConfigFile' "$configurator" || {
  echo "Configurator must check and log Rime deploy_config_file results" >&2
  exit 1
}

grep -q 'ApplyRimeSyncResults' "$configurator" || {
  echo "Configurator must centralize post-sync import and redeploy" >&2
  exit 1
}

printf '%s\n' "$sync_user_data_block" | grep -q 'RunRimeSyncUserData(rime, "webdav-sync-export")' || {
  echo "/sync must check Rime user dict export before WebDAV sync" >&2
  exit 1
}

printf '%s\n' "$sync_user_data_block" | grep -q 'ApplyRimeSyncResults(rime, "webdav-sync-import")' || {
  echo "/sync must import pulled user dictionaries and redeploy Rime" >&2
  exit 1
}

printf '%s\n' "$sync_user_data_block" | grep -q 'Qiwo WebDAV sync completed, but Rime user dictionary' || {
  echo "/sync must report successful WebDAV with failed Rime import/deploy" >&2
  exit 1
}

printf '%s\n' "$sync_user_dict_block" | grep -q 'CreateMutex(NULL, TRUE, L"WeaselDeployerMutex")' || {
  echo "/sync-user-dict must use the deployer mutex" >&2
  exit 1
}

printf '%s\n' "$sync_user_dict_block" | grep -q 'client.StartMaintenance()' || {
  echo "/sync-user-dict must enter Weasel maintenance mode" >&2
  exit 1
}

printf '%s\n' "$sync_user_dict_block" | grep -q 'client.EndMaintenance()' || {
  echo "/sync-user-dict must leave Weasel maintenance mode" >&2
  exit 1
}

printf '%s\n' "$sync_user_dict_block" | grep -q 'RunRimeSyncUserData(rime, "webdav-user-dict-export")' || {
  echo "/sync-user-dict must check Rime user dict export before WebDAV sync" >&2
  exit 1
}

printf '%s\n' "$sync_user_dict_block" | grep -q 'std::wstring args = L"sync-user-dict "' || {
  echo "/sync-user-dict must keep using qiwo-rime-sync sync-user-dict mode" >&2
  exit 1
}

printf '%s\n' "$sync_user_dict_block" | grep -q 'ApplyRimeSyncResults(rime, "webdav-user-dict-import")' || {
  echo "/sync-user-dict must import pulled user dictionaries and redeploy Rime" >&2
  exit 1
}

if printf '%s\n%s\n' "$sync_user_data_block" "$sync_user_dict_block" | grep -q 'rime->sync_user_data();'; then
  echo "Sync flows must not ignore Rime sync_user_data return values" >&2
  exit 1
fi

grep -q 'std::wstring(L"/sync-user-dict")' "$server_app" || {
  echo "Auto-sync must continue to invoke /sync-user-dict" >&2
  exit 1
}

grep -q 'return configurator.SyncUserDict();' "$deployer" || {
  echo "WeaselDeployer /sync-user-dict must dispatch to SyncUserDict" >&2
  exit 1
}

# 密码永远走继承的环境变量，绝不上命令行——同用户的任何进程都能读到别人的
# 命令行。本分支原本在环境变量为空时回落到 `--password <明文>`，合并时若直接
# 取本分支的版本就会把这个回落带回来。
if grep -qE '\-\-password "' "$root/WeaselDeployer/Configurator.cpp"; then
  echo "Configurator must never pass the WebDAV password on the command line" >&2
  exit 1
fi
# 两条同步路径（/sync 与 /sync-user-dict）各有一处，都必须走环境变量。
# 只断言「存在」是不够的：改坏其中一处，另一处仍能让断言通过。
env_pass_count=$(grep -c 'SetEnvironmentVariableW(L"QIWO_WEBDAV_PASSWORD"'   "$root/WeaselDeployer/Configurator.cpp")
if [ "$env_pass_count" -ne 2 ]; then
  echo "Both sync paths must hand the password to the child through the" >&2
  echo "environment; found $env_pass_count of 2 SetEnvironmentVariableW calls" >&2
  exit 1
fi

echo "PASS: Qiwo Windows sync import/deploy checks"
