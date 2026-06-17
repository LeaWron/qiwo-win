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
