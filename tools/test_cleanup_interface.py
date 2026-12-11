"""Exercise the packaged Windows GUI executable through real inherited pipes."""
import ctypes
from pathlib import Path
import subprocess

output = Path('output')
program = next((output / name for name in ('QiwoDeployer.exe', 'WeaselDeployer.exe') if (output / name).is_file()), None)
assert program is not None, 'Native deployer missing'
result = subprocess.run([str(program.resolve()), '/cleanup-capability'], capture_output=True, timeout=20)
assert result.returncode == 0 and result.stdout.strip() == b'qiwo-cleanup-v2', result
result = subprocess.run([str(program.resolve()), '/cleanup', 'invalid'], capture_output=True, timeout=20)
assert result.returncode == 3, result.returncode
kernel = ctypes.WinDLL('kernel32', use_last_error=True)
kernel.CreateMutexW.restype = ctypes.c_void_p
kernel.CreateMutexW.argtypes = [ctypes.c_void_p, ctypes.c_int, ctypes.c_wchar_p]
kernel.CloseHandle.argtypes = [ctypes.c_void_p]
gate = kernel.CreateMutexW(None, True, 'QiwoDeployerMutex')
assert gate
try:
    result = subprocess.run([str(program.resolve()), '/cleanup', 'a' * 64], capture_output=True, timeout=20)
    assert result.returncode == 1, 'Cleanup must refuse while sync/deployment owns the gate'
    result = subprocess.run([str(program.resolve()), '/sync'], timeout=20)
    assert result.returncode == 5, 'Auto-sync must retry a busy deployer'
finally:
    kernel.CloseHandle(gate)
print('PASS: native cleanup capability over inherited stdout, ID validation and task exclusion')
