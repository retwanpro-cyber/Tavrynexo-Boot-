# Tavrynexo Boot
Bootable USB creator for Windows 10/11 (C++ / Win32, no dependencies). English + Arabic.
Developer: Radwan Al-Masouri (رضوان المسوري)

## Build
1. Put your icon at `assets/icon.ico`.
2. Upload everything to a GitHub repo -> Actions -> "Build Tavrynexo Boot" -> download artifact `TavrynexoBoot-x64`.

## Modes
- Windows installation: partitions + formats the USB (diskpart), extracts the ISO, splits install.wim for FAT32, writes boot sector (MBR), optional TPM/Secure Boot/RAM bypass.
- DD image mode: raw write of hybrid ISO/IMG (Linux and others).
