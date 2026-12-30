<div align="center">

# StretchCTL

**Utilitas CLI Ringan untuk Resolusi Desktop, Stretch Scaling & Profil Layar di Windows 10/11**

[English](README.md) · [Bahasa Indonesia](README.id.md)

[![Platform](https://img.shields.io/badge/Platform-Windows%2010%2F11%20x64-0078D6?style=flat-square)](#persyaratan)
[![Language](https://img.shields.io/badge/C%2B%2B-17-00599C?style=flat-square)](CMakeLists.txt)
[![Build](https://img.shields.io/badge/Build-CMake%20%7C%20Ninja-2F855A?style=flat-square)](BUILD.md)
[![Runtime](https://img.shields.io/badge/Dependencies-Tanpa%20Runtime-4A5568?style=flat-square)](#persyaratan)
[![Release](https://img.shields.io/github/v/release/lawiis/StretchCTL?style=flat-square&color=E05D44&label=Release)](https://github.com/lawiis/StretchCTL/releases/latest)

</div>

---

**StretchCTL** memudahkan Anda mengganti dan men-stretch seluruh resolusi desktop Windows (misalnya `1280x960` atau `1440x1080` di monitor `1920x1080`) langsung dari terminal, lengkap dengan backup otomatis dan rollback berwaktu agar layar tidak pernah tersangkut di mode yang error.

## Unduh

Ambil build standalone dari [rilis terbaru](https://github.com/lawiis/StretchCTL/releases/latest):

1. Unduh `StretchCTL-1.1.0-win64.zip` dan ekstrak di mana saja (tanpa runtime tambahan).
2. Tambahkan foldernya ke `PATH` — opsional, salin `stretchctl.exe` jadi `ctl.exe`
   supaya panggilannya cukup `ctl` dari folder mana pun (lihat [INSTALL.md](INSTALL.md)).
3. Jalankan `ctl` — langsung muncul daftar resolusi bernomor siap dipilih.

## Fitur Utama

- **Stretch Desktop Sekali Jalan**: Ubah resolusi ke rasio 4:3 atau 16:10 sekaligus atur scaling Windows CCD (`full`, `aspect`, `center`, `identity`) dalam satu perintah.
- **Keamanan Rollback Otomatis**: Setiap perubahan layar menyimpan snapshot terlebih dahulu dan memberi hitungan mundur konfirmasi 15 detik. Jika tidak dikonfirmasi, layar otomatis kembali ke pengaturan sebelumnya.
- **Profil Resolusi JSON**: Simpan konfigurasi favorit (misalnya `gaming`, `native`, `kerja`) lalu terapkan kapan saja.
- **Dukungan Multi-Monitor**: Pilih monitor berdasarkan indeks, nama perangkat (`DISPLAY1`), atau nama layar—dengan fallback aman ke monitor utama jika monitor dicabut.
- **Mandiri & Tanpa Dependensi**: Satu file `.exe` statis berbasis Win32 & DXGI API. Tidak perlu install Python, Node.js, atau .NET.
- **Ramah Script**: Mendukung `--json`, `--yes`, `--timeout`, dan exit code yang konsisten untuk otomasi.

> **Tips** — salin exe release ke `bin\ctl.exe` di `PATH` supaya cukup dipanggil
> `ctl` dari folder mana pun (lihat INSTALL.md).

## Mulai Cepat

```powershell
# 0. GUI di browser (paling ramah untuk yang tidak suka terminal)
stretchctl gui

# 1. Cek GPU, monitor aktif, status scaling, dan daftar resolusi utama
stretchctl info

# 2. Lihat daftar mode — jalankan TANPA argumen untuk daftar bernomor
stretchctl modes --aspect 4:3

# 3. Pakai nomor dari daftar (tanpa ngetik resolusi!) atau ketik manual
stretchctl set 2                          # entri #2 di daftar modes
stretchctl set 1280x960 --scaling full    # format manual tetap jalan

# 4. Terapkan langsung tanpa konfirmasi (cocok untuk script)
stretchctl set 1280x960 --scaling full --yes

# 5. Kembalikan ke resolusi native
stretchctl native --yes
```

## Perintah Penting

| Kebutuhan | Perintah |
| :--- | :--- |
| **Buka GUI web ramah pemula (bertema Natal 🎄)** | `stretchctl gui` |
| Cek info sistem & layar | `stretchctl info` |
| Lihat semua mode resolusi | `stretchctl modes` |
| Filter rasio aspek | `stretchctl modes --aspect 4:3` |
| Ubah resolusi + refresh rate | `stretchctl set 1440x1080@60` |
| Terapkan mode lewat nomor daftar | `stretchctl modes` lalu `stretchctl set 2` |
| Kembali ke resolusi native | `stretchctl native` |
| Cek atau ubah mode scaling | `stretchctl scaling status` / `stretchctl scaling full` |
| Simpan pengaturan jadi profil | `stretchctl profile save gaming` |
| Pakai / daftar / hapus profil | `stretchctl profile apply gaming` / `list` / `delete gaming` |
| Buat backup manual | `stretchctl backup --note "sebelum test"` |
| Pulihkan backup terakhir | `stretchctl restore --latest` |
| Daftar atau pilih monitor | `stretchctl monitor list` / `stretchctl monitor select 1` |

> [!NOTE]
> **Catatan Scaling Driver GPU:** Windows `SetDisplayConfig` mengatur scaling CCD, tetapi kontrol penuh *"Perform scaling on: GPU"* dan *"Override the scaling mode set by games and programs"* dikelola oleh driver GPU (seperti NVIDIA Control Panel). Jika driver menolak atau menimpa perubahan scaling, StretchCTL melaporkan batasannya secara jujur dan menampilkan langkah pengaturan di Control Panel GPU.

## Persyaratan

- Windows 10 atau Windows 11 (64-bit)
- Tidak membutuhkan runtime tambahan
- Dijalankan dari sesi desktop Windows interaktif yang aktif (`WinSta0\Default`)

## Cara Build dari Source

```powershell
# Release x64 (MinGW + Ninja)
cmake -S . -B build/release -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/release

# Jalankan unit test otomatis
ctest --test-dir build/release --output-on-failure
```

Untuk panduan build MSVC, Debug build, dan pembuatan paket ZIP portabel, lihat [BUILD.md](BUILD.md).

## Lokasi Penyimpanan Data

StretchCTL menyimpan konfigurasi, profil, backup, dan log secara rapi di `%LOCALAPPDATA%\StretchCTL\`:

```text
%LOCALAPPDATA%\StretchCTL\
├── config\config.json
├── profiles\*.json
├── backups\*.json
├── logs\stretchctl.log
└── cache\
```

## Dokumentasi Lengkap

- [Panduan Instalasi](INSTALL.md)
- [Referensi Perintah & Flag](USAGE.md)
- [Panduan Build & Pengujian](BUILD.md)
- [Pemecahan Masalah & Batasan Driver](TROUBLESHOOTING.md)
- [English Documentation](README.md)
