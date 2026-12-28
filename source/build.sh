#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
python3 ../tools/generate_localization.py --check
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
gcc -S -mabi=ms -mno-red-zone -mgeneral-regs-only -ffreestanding -fno-stack-protector -fno-asynchronous-unwind-tables -fno-shrink-wrap -fno-shrink-wrap-separate -fpie -O2 -fno-builtin -fno-tree-loop-distribute-patterns -DPORTABLE_BUILD fast_travel.c -o "$tmp/fast_travel.s"
cat > "$tmp/kernel32.s" <<'STUB'
.text
.globl ReadProcessMemory
ReadProcessMemory:
  xor %eax,%eax
  ret
.globl MultiByteToWideChar
MultiByteToWideChar:
  ret
.globl CompareStringOrdinal
CompareStringOrdinal:
  ret
.globl GetModuleFileNameW
GetModuleFileNameW:
  ret
.globl CreateDirectoryW
CreateDirectoryW:
  ret
.globl CreateFileW
CreateFileW:
  ret
.globl ReadFile
ReadFile:
  ret
.globl WriteFile
WriteFile:
  ret
.globl FlushFileBuffers
FlushFileBuffers:
  ret
.globl CloseHandle
CloseHandle:
  ret
.globl MoveFileExW
MoveFileExW:
  ret
.globl DeleteFileW
DeleteFileW:
  ret
.globl GetLastError
GetLastError:
  ret
.globl GetCurrentProcessId
GetCurrentProcessId:
  ret
STUB
printf 'LIBRARY KERNEL32.dll\nEXPORTS\nReadProcessMemory\nMultiByteToWideChar\nCompareStringOrdinal\nGetModuleFileNameW\nCreateDirectoryW\nCreateFileW\nReadFile\nWriteFile\nFlushFileBuffers\nCloseHandle\nMoveFileExW\nDeleteFileW\nGetLastError\nGetCurrentProcessId\n' > "$tmp/kernel32.def"
python3 as_coff.py "$tmp/kernel32.s" "$tmp/kernel32.obj"
ld -mi386pep --dll --entry 0 --out-implib "$tmp/kernel32.a" -o "$tmp/kernel32.stub.dll" "$tmp/kernel32.obj" "$tmp/kernel32.def"
python3 as_coff.py "$tmp/fast_travel.s" "$tmp/fast_travel.obj"
printf 'LIBRARY FastTravel.dll\nEXPORTS\nCanopyModInit\nCanopyManifest DATA\n' > "$tmp/mod.def"
ld -mi386pep --dll --entry 0 --dynamicbase --nxcompat --high-entropy-va --enable-reloc-section -o ../mods/FastTravel.dll "$tmp/fast_travel.obj" "$tmp/mod.def" "$tmp/kernel32.a"

# Test the linked artifact, not only the host-compiled C source.
python3 ../tests/validate_pe.py ../mods/FastTravel.dll
python3 ../tests/pe_storage_test.py ../mods/FastTravel.dll
