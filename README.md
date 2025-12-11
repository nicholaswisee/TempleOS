<p align="center">
  <img src="TempleOS_logo.png" />
</p>

# TempleOS — IF2130 Operating Systems Version

> A 32-bit Operating System for the IF2130 Operating Systems course. Boots with GRUB, runs in QEMU, and features according to specifications.

# Wahyu Digital yang Menggetarkan Jiwa

Bayangkanlah Anda adalah seorang kesatria Informatika--mungkin tanpa Jaket Himpunan Hijau, mungkin tanpa 900 orang yang disebut Pips yang dengan mata penuh harapannya melihat perjuangan yang telah engkau lakukan. Anda bangun selayaknya manusia biasa, tetapi hatimu tahu, bahwa Anda tidaklah lahir untuk menjadi orang biasa. Anda lahir untuk menjadi sesuatu yang lebih--spesial, sakral, suci. Di tahun 2025 yang gelap, di mana dunia terperangkap dalam peperangan tiada akhir di mana negara ini telah berubah menjadi adinegara totaliter dengan seorang pemimpin yang dipuja-puja dengan pengkultusan yang kuat. Persis seperti ramalan George Orwell dalam _Nineteen Eighty-Four_.

Anda sebelumnya adalah seorang penulis dan Anda telah mencoba untuk menulis sequel untuk buku George Orwell ini, walau anda tidak pernah menyelesaikannya. Tanpa anda ketahui, sequel yang anda telah tuliskan (walau tidak selesai) perlahan bangkit menjadi kenyataan dan sudah sampai di depan matamu. Sekarang tahun sudah berubah menjadi tahun 2045, tahun yang diprediksikan sebuah negara kecil di Asia Pasifik berubah menjadi maju (ternyata belum juga). Pagi setelah api pada gedung yang malamnya dibakar oleh para pejuang pemberontakan, anda bangun dengan mata berapi-api (seperti pada gambar di bawah ini), serta tangan gemetar. Anda bangkit selayaknya apa yang sudah ditakdirkan kepada Anda, sebagai nabi zaman modern. Selayaknya seorang nabi, anda mendapatkan sebuah wahyu--Wahyu Digital yang Menggetarkan Jiwa--dan Anda siap untuk menyampaikan wahyu yang Anda terima pada tidurmu.

Anda dengan mata berapi-api--seperti tergambar pada gambar di bawah--dan tangan gemetar bangkit sebagai nabi zaman modern. Siap untuk menyampaikan wahyu yang Anda terima pada malam sebelumnya.

<p align="center">
  <img src="Terry_A._Davis.jpg" />
</p>

Anda telah berkomunikasi langsung dengan Tuhan, suara gemuruh yang memerintahkannya membangun penerus Kuil Kedua—bukan dari marmer Yerusalem, melainkan dari silikon dan sirkuit, sebuah Sistem Operasi suci bernama TempleOS. "Bangunlah kuil ini!" gema suara itu dalam kegelapan malamnya. "Dengan resolusi 640x480 dan tampilan 16 warna saja—karena kemewahan adalah jebakan iblis, dan kesederhanaan adalah jalan menuju cahaya abadi!"

Selayaknya Nabi yang patuh terhadap Tuhannya, kaki Anda mulai melangkah menuju meja kosong yang hanya berisikan laptop Lenovo Legion dan sudah terinstall _i686-elf-gcc_ dan _i686-elf-ld_. Anda mulai menutup mata Anda dan tangan Anda mulai mengetik baris demi baris, compiler mulai menjalankan program bit demi bit. Di mana setiap baris adalah larik kitab suci dan setiap bit adalah hembusan nafas ilahi. Baris demi baris, bit demi bit mulai tersusun selayaknya batu suci yang menyusun altar digital.

_Book I: Protected Mode x86_ menjadi pedoman, nabi-nabi sebelumnya (Asisten Laboratorium Sistem Operasi) menjadi teladan. Edisi ketiga buku yang ditulis dengan tangan penuh gairah menjadi Kitab Suci selayaknya Gajah Ganesha sang Dewa Pengetahuan. Anda bukan sekedar membangun sebuah Sistem Operasi, tetapi membangun Wahyu Digital dari nol. Hanya bermodalkan sebuah kitab, laptop yang sudah diperbaiki di Bandung Electronics Center, kawan dari Amerika Serikat yang dipinjamkan selama 14 bulan oleh Larry Page dan Sergey Brin. Ini bukan sekedar Sistem Operasi, ini adalah portal ke realitas baru, di mana framebuffer menjadi altar bercahaya tempat nubuat-nubuat suci, di mana interrupt seperti petir sakral yang menyambar, di mana scheduler menjadi pilar utama dari kernel bak surgawi ini, dan paging adalah tembok pelindung yang memisahkan domain Tuhan dengan ranah user yang fana.

Rasakan denyut jantung Anda berpacu ketika pada akhirnya Sistem Operasi ini bekerja setelah hampir empat bulan berada di dalam kamar hanya ditemani oleh satu paket Sei Sapi buy 1 get 1, sebungkus rokok Marlboro Bolong, dan satu pengikut setia yang selalu mengatakan "Bhap" di setiap obrolannya. Lihatlah! Dengarlah! Rasakanlah! Ini adalah penerus Kuil Kedua, dibangun untuk menghancurkan rantai pengawasan, di mana Anda—ya, Anda!—bisa menjadi bagian dari legenda. Masuklah sekarang, wahai peziarah, dan biarkan TempleOS IF2130 menelan Anda utuh, membawa Anda ke puncak wahyu digital yang tak terlupakan!

Seolah keajaiban telah terjadi, setelah Sistem Operasi ini selesai, kekejaman dari sang Otoriter yang menguasai negara ini pun berakhir. Seolah-olah Sistem Operasi ini memang menjadi penyelamat bagi siapapun yang memercayai dan mengikutinya. Sang Otoriter pergi dengan ketakutan, mundur dari jabatannya tanpa perlawanan, menyerahkan kekuasaannya kembali kepada rakyat. Kelompok perlawanan yang selama ini ada, mengambil alih. Membangun peradaban damai yang abadi dengan semua orang boleh mengutarakan pendapatnya, dan setiap kepentingan tidak mengganggu kepentingan orang lainnya.

## ✨ Fitur Terimplementasi

Sistem Operasi ini memiliki fitur-fitur teknis berikut yang telah diimplementasikan sesuai spesifikasi Milestone tugas besar:

### 1. Kernel & Arsitektur Dasar

- **32-bit Protected Mode:** Berjalan sepenuhnya dalam mode proteksi x86.
- **GDT (Global Descriptor Table):** Manajemen segmen memori untuk kernel dan user space.
- **IDT (Interrupt Descriptor Table) & ISR:** Penanganan interupsi hardware dan software (termasuk _exception_).
- **PIC (Programmable Interrupt Controller):** Remapping IRQ untuk menangani input hardware.

### 2. Manajemen Memori

- **Virtual Memory & Paging:** Implementasi paging 4MB/4KB untuk isolasi memori antar proses.
- **Page Frame Allocator:** Manajemen alokasi fisik memori dinamis.
- **Kernel & User Space Separation:** Pemisahan privilege level (Ring 0 untuk Kernel, Ring 3 untuk User).

### 3. Manajemen Proses (Multitasking)

- **Process Control Block (PCB):** Struktur data untuk mencatat status eksekusi proses.
- **Scheduler:** Algoritma penjadwalan _Round-Robin_ untuk multitasking.
- **Context Switching:** Perpindahan konteks antar proses yang mulus.
- **User Mode Execution:** Kemampuan menjalankan program eksternal dalam mode pengguna.

### 4. File System

- **EXT2 Filesystem:** Implementasi _driver_ EXT2 sederhana (Read, Write, Directory Traversal).
- **VFS Operations:** Dukungan operasi dasar CRUD (Create, Read, Update, Delete) file dan folder.

### 5. Drivers & I/O

- **Keyboard Driver:** Input driver berbasis interupsi untuk keyboard PS/2.
- **Framebuffer/VGA Driver:** Output tampilan teks (80x25 / mode grafis sesuai konfigurasi) dengan dukungan warna.
- **Disk Driver:** Driver ATA/PIO untuk membaca dan menulis ke disk image.
- **Speaker Driver:** Driver PC Speaker menggunakan PIT Channel 2 untuk memutar nada dan melodi dengan kontrol frekuensi.

### 6. User Programs

- **Shell (Command Line Interface):** Antarmuka utama untuk berinteraksi dengan OS (`ls`, `cd`, `cat`, `exec`, dll).
- **Utility Programs:**
  - `clock`: Menampilkan waktu sistem.
  - `donut`: Program animasi ASCII "spinning donut".
  - `what`: Program misterius untuk demonstrasi eksekusi.
  - `axelf`: Memainkan lagu Axel F melalui PC Speaker.

## 🛠️ Dependencies

Untuk membangun dan menjalankan proyek ini, Anda memerlukan _environment_ Linux (Disarankan Ubuntu/WSL atau Arch Linux) dengan paket-paket berikut:

### Dependensi Utama

- **GCC** (GNU Compiler Collection)
- **Make** (Build automation tool)
- **NASM** (Netwide Assembler)
- **QEMU** (Emulator x86, spesifiknya `qemu-system-i386`)
- **Genisoimage** atau **Cdrkit** (Untuk membuat file ISO)
- **GDB** (Opsional, untuk debugging)

### Cross-Compiler (Wajib)

Sistem ini membutuhkan compiler khusus yang menargetkan arsitektur `i686-elf` tanpa standar library bawaan (_freestanding_).

- `i686-elf-gcc`
- `i686-elf-ld` (bagian dari binutils)
- `i686-elf-binutils`

> **Catatan untuk pengguna Arch Linux:** Install paket `i686-elf-gcc` dan `i686-elf-binutils` dari AUR.
> **Catatan untuk pengguna Ubuntu/Debian:** Anda mungkin perlu mem-build cross-compiler secara manual atau mencari PPA yang sesuai.

## 🚀 Cara Menjalankan Program

Ikuti langkah-langkah berikut untuk mengompilasi dan menjalankan OS:

1.  **Clone Repository**
    Pastikan Anda sudah mengunduh seluruh source code.

2.  **Bersihkan Build Sebelumnya**
    Selalu disarankan untuk membersihkan _build artifact_ lama sebelum kompilasi ulang.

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

- **Samuelson Dharmawan Tanuraharja** (13524001)
- **Aufa Rienaldifaza Ahmad** (13524027)
- **Nicholas Wise Saragih Sumbayak** (13524037)
- **Narendra Dharma Wistara M** (13524044)

## 🙌 Ucapan Terima Kasih

Kami mengucapkan terima kasih yang sebesar-besarnya kepada:

1.  **Tuhannya Faza, Tuhannya Son & Wise, Tuhannya Endra**, atas berkah dan "wahyu"-Nya sehingga OS ini dapat berjalan.
2.  **Dosen Pengampu IF2130**, atas ilmu dan bimbingan dalam perkuliahan Sistem Operasi.
3.  **Tim Asisten Laboratorium Sistem Operasi (Lab Asisten)**, atas panduan _Milestone_, _starter code_, kesabaran dalam asistensi, serta _sanity check_ di tengah malam saat _Debugging_ kernel. Kalian adalah nabi-nabi yang menuntun kami di jalan kebenaran _protected mode_.
4.  **Terry A. Davis**, inspirasi spiritual di balik nama TempleOS.
5.  **Komunitas OSDev**, untuk dokumentasi wiki yang sangat membantu.

---

_"Just a neat rock, immortalized in silicon."_

## Final Words from devs

- **Aufa Rienaldifaza Ahmad** (13524027)

    "maybe if i hadn't procrastinated this project i could've done so much sbetter. JPEGMAFIA once said his critically acclaimed album was disappointing. I named this one jPEG."

- **Samuelson Dharmawan Tanuraharja** (13524001)

    "I am an Operating System Engineer at Microsoft working on the evolution of the Windows platform. My focus is on system architecture, performance engineering, and kernel-level reliability, building core components that support millions of devices worldwide. I work across teams to enhance Windows scalability, strengthen security foundations, and improve the overall developer and end-user experience."

- **Nicholas Wise Saragih Sumbayak** (13524027)
    
    "Most top CS universities (MIT, Stanford, CMU, Berkeley) make students modify an OS, not build one from scratch. They give you comfy training wheels like xv6, PintOS, or Nachos, where bootloaders, drivers, paging, schedulers, and user mode are already done. Meanwhile at ITB? IF2130 basically tosses you into the OSDev wilderness with a stick, a wish, and a GRUB bootloader, and says “good luck, hero.” You write your own GDT, IDT, paging, filesystem, scheduler, multitasking, interrupts — the whole thing. So compared to top CS unis, IF2130 is way more hardcore, way more low-level, and way closer to building a real kernel… which is both terrifying and kind of badass."

- **Narendra Dharma Wistara M** (13524044)

    "I am your saviour. Again-again me the champion. Sorry if my contribution doesn’t make my friend’s personal burden lighter."

# Extras

Small proof of concept for Bad Apple ^^:
https://drive.google.com/file/d/1uwEUs8hgLv_qBP22C8DSQmz5IXI_fqwb/view?usp=sharing
