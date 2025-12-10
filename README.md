<p align="center">
  <img src="TempleOS_logo.png" alt="TempleOS Logo" width="150"/>
</p>

# TempleOS — IF2130 Operating Systems Version

> A 32-bit Operating System for the IF2130 Operating Systems course. Boots with GRUB, runs in QEMU, and features functionalities built from scratch.

## 📖 Wahyu Digital yang Menggetarkan Jiwa

Di tahun 2025 yang gelap, di mana dunia terperangkap dalam peperangan tiada akhir dan kemewahan yang menipu, Anda bangkit sebagai kesatria Informatika. Sebuah wahyu digital turun kepada Anda untuk membangun penerus Kuil Kedua—bukan dari marmer, melainkan dari silikon dan sirkuit.

Ini adalah **TempleOS IF2130**: sebuah Sistem Operasi suci 32-bit yang dibangun dari nol (from scratch) menggunakan bahasa C dan Assembly. Sistem ini adalah manifestasi dari ketekunan, dedikasi, dan sedikit kegilaan dalam memanipulasi bit demi bit memori untuk menciptakan harmoni antara *hardware* dan *software*.

## ✨ Fitur Terimplementasi

Sistem Operasi ini memiliki fitur-fitur teknis berikut yang telah diimplementasikan sesuai spesifikasi Milestone tugas besar:

### 1. Kernel & Arsitektur Dasar
* **32-bit Protected Mode:** Berjalan sepenuhnya dalam mode proteksi x86.
* **GDT (Global Descriptor Table):** Manajemen segmen memori untuk kernel dan user space.
* **IDT (Interrupt Descriptor Table) & ISR:** Penanganan interupsi hardware dan software (termasuk *exception*).
* **PIC (Programmable Interrupt Controller):** Remapping IRQ untuk menangani input hardware.

### 2. Manajemen Memori
* **Virtual Memory & Paging:** Implementasi paging 4MB/4KB untuk isolasi memori antar proses.
* **Page Frame Allocator:** Manajemen alokasi fisik memori dinamis.
* **Kernel & User Space Separation:** Pemisahan privilege level (Ring 0 untuk Kernel, Ring 3 untuk User).

### 3. Manajemen Proses (Multitasking)
* **Process Control Block (PCB):** Struktur data untuk mencatat status eksekusi proses.
* **Scheduler:** Algoritma penjadwalan *Round-Robin* untuk multitasking.
* **Context Switching:** Perpindahan konteks antar proses yang mulus.
* **User Mode Execution:** Kemampuan menjalankan program eksternal dalam mode pengguna.

### 4. File System
* **EXT2 Filesystem:** Implementasi *driver* EXT2 sederhana (Read, Write, Directory Traversal).
* **VFS Operations:** Dukungan operasi dasar CRUD (Create, Read, Update, Delete) file dan folder.

### 5. Drivers & I/O
* **Keyboard Driver:** Input driver berbasis interupsi untuk keyboard PS/2.
* **Framebuffer/VGA Driver:** Output tampilan teks (80x25 / mode grafis sesuai konfigurasi) dengan dukungan warna.
* **Disk Driver:** Driver ATA/PIO untuk membaca dan menulis ke disk image.

### 6. User Programs
* **Shell (Command Line Interface):** Antarmuka utama untuk berinteraksi dengan OS (`ls`, `cd`, `cat`, `exec`, dll).
* **Utility Programs:**
    * `clock`: Menampilkan waktu sistem.
    * `donut`: Program animasi ASCII "spinning donut".
    * `what`: Program misterius untuk demonstrasi eksekusi.

## 🛠️ Dependencies

Untuk membangun dan menjalankan proyek ini, Anda memerlukan *environment* Linux (Disarankan Ubuntu/WSL atau Arch Linux) dengan paket-paket berikut:

### Dependensi Utama
* **GCC** (GNU Compiler Collection)
* **Make** (Build automation tool)
* **NASM** (Netwide Assembler)
* **QEMU** (Emulator x86, spesifiknya `qemu-system-i386`)
* **Genisoimage** atau **Cdrkit** (Untuk membuat file ISO)
* **GDB** (Opsional, untuk debugging)

### Cross-Compiler (Wajib)
Sistem ini membutuhkan compiler khusus yang menargetkan arsitektur `i686-elf` tanpa standar library bawaan (*freestanding*).
* `i686-elf-gcc`
* `i686-elf-ld` (bagian dari binutils)
* `i686-elf-binutils`

> **Catatan untuk pengguna Arch Linux:** Install paket `i686-elf-gcc` dan `i686-elf-binutils` dari AUR.
> **Catatan untuk pengguna Ubuntu/Debian:** Anda mungkin perlu mem-build cross-compiler secara manual atau mencari PPA yang sesuai.

## 🚀 Cara Menjalankan Program

Ikuti langkah-langkah berikut untuk mengompilasi dan menjalankan OS:

1.  **Clone Repository**
    Pastikan Anda sudah mengunduh seluruh source code.

2.  **Bersihkan Build Sebelumnya**
    Selalu disarankan untuk membersihkan *build artifact* lama sebelum kompilasi ulang.
    ```bash
    make clean
    ```

3.  **Build dan Run (Otomatis)**
    Perintah ini akan melakukan kompilasi kernel, membuat image disk, membuat ISO, dan langsung menjalankan QEMU.
    ```bash
    make run
    ```

4.  **Mode Debugging (Opsional)**
    Jika ingin menjalankan dengan GDB terlampir untuk debugging kernel:
    ```bash
    make debug
    ```

## 👥 Contributors

Mahasiswa Teknik Informatika ITB 2024 - IF2130 Sistem Operasi:

* **Samuelson Dharmawan Tanuraharja** (13524001)
* **Aufa Rienaldifaza Ahmad** (13524027)
* **Nicholas Wise Saragih Sumbayak** (13524037)
* **Narendra Dharma Wistara M** (13524044)

## 🙌 Ucapan Terima Kasih

Kami mengucapkan terima kasih yang sebesar-besarnya kepada:

1.  **Tuhannya Faza, Tuhannya Son & Wise, Tuhannya Endra**, atas berkah dan "wahyu"-Nya sehingga OS ini dapat berjalan.
2.  **Dosen Pengampu IF2130**, atas ilmu dan bimbingan dalam perkuliahan Sistem Operasi.
3.  **Tim Asisten Laboratorium Sistem Operasi (Lab Asisten)**, atas panduan *Milestone*, *starter code*, kesabaran dalam asistensi, serta *sanity check* di tengah malam saat *Debugging* kernel. Kalian adalah nabi-nabi yang menuntun kami di jalan kebenaran *protected mode*.
4.  **Terry A. Davis**, inspirasi spiritual di balik nama TempleOS.
5.  **Komunitas OSDev**, untuk dokumentasi wiki yang sangat membantu.

---
*"Just a neat rock, immortalized in silicon."*
