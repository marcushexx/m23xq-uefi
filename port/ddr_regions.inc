  // DDR Regions - Samsung Galaxy M23 5G (m23xq), 4 GB
  //
  // RamManagerDxe turns EVERY hole in this table into free memory, so each secure or
  // firmware-owned range has to be listed even though UEFI never touches it.
  // [S] = Samsung M23 DTS, [L] = lagoon.dtsi, [K] = kievPkg (Moto G 5G, same SoC), [?] = assumption,
  // [P] = read from the phone itself (M236BXXSEEZB1): live FDT and uefiplat.cfg in xbl
  // LLCC0 is the last-level cache controller's register block (live.dts cache-controller@9200000), not RAM.
  // Windows zeroes the lowest free page during HAL start-up; when this was AddMem/BsData it hit these registers and the SoC hung.
  {"LLCC0",             0x09200000, 0x00050000, AddDev, MMAP_IO, UNCACHEABLE, MmIO, NS_DEVICE},                            //
  {"HYP",               0x80000000, 0x00600000, AddMem, MEM_RES, UNCACHEABLE, Reserv, UNCACHED_UNBUFFERED_XN},             // [L]
  {"XBL AOP",           0x80600000, 0x00260000, AddMem, MEM_RES, UNCACHEABLE, Reserv, UNCACHED_UNBUFFERED_XN},             // [L] starts at 0x80700000, 1 MiB margin
  {"AOP CMD DB",        0x80860000, 0x00020000, AddMem, MEM_RES, UNCACHEABLE, Reserv, UNCACHED_UNBUFFERED_XN},             // [L]
  {"RSRV Low",          0x80880000, 0x0007F000, AddMem, MEM_RES, UNCACHEABLE, Reserv, UNCACHED_UNBUFFERED_XN},             // gap between firmware areas, kept away from the OS
  {"SEC Apps",          0x808FF000, 0x00001000, AddMem, MEM_RES, UNCACHEABLE, Reserv, UNCACHED_UNBUFFERED_XN},             // [L]
  {"SMEM",              0x80900000, 0x00200000, AddMem, MEM_RES, UNCACHEABLE, Reserv, UNCACHED_UNBUFFERED_XN},             // [L]
  {"CDSP Secure",       0x80B00000, 0x01E00000, AddMem, MEM_RES, UNCACHEABLE, Reserv, UNCACHED_UNBUFFERED_XN},             // [L]
  {"PIL Reserved",      0x84800000, 0x17000000, AddMem, MEM_RES, UNCACHEABLE, Reserv, UNCACHED_UNBUFFERED_XN},             // [P] ADSP starts at 0x84800000
  {"Sched Heap",        0x9DB60000, 0x00400000, AddMem, SYS_MEM, SYS_MEM_CAP, BsData, WRITE_BACK_XN},                      // [P]
  {"FV Region",         0x9F800000, 0x00200000, AddMem, SYS_MEM, SYS_MEM_CAP, BsData, WRITE_BACK_XN},                      // [P]
  {"ABOOT FV",          0x9FA00000, 0x00100000, AddMem, SYS_MEM, SYS_MEM_CAP, Reserv, WRITE_BACK_XN},                      // [K] shortened because of HDM
  {"HDM",               0x9FB00000, 0x00100000, AddMem, MEM_RES, UNCACHEABLE, Reserv, UNCACHED_UNBUFFERED_XN},             // [S] 4 KiB used
  {"UEFI FD",           0x9FC00000, 0x00300000, AddMem, SYS_MEM, SYS_MEM_CAP, BsData, WRITE_BACK},                         // [P]
  {"SEC Heap",          0x9FF00000, 0x0008C000, AddMem, SYS_MEM, SYS_MEM_CAP, BsData, WRITE_BACK_XN},                      // [P]
  {"CPU Vectors",       0x9FF8C000, 0x00001000, AddMem, SYS_MEM, SYS_MEM_CAP, BsData, WRITE_BACK},                         // [P]
  {"MMU PageTables",    0x9FF8D000, 0x00003000, AddMem, SYS_MEM, SYS_MEM_CAP, BsData, WRITE_BACK_XN},                      // [P]
  {"UEFI Stack",        0x9FF90000, 0x00040000, AddMem, SYS_MEM, SYS_MEM_CAP, BsData, WRITE_BACK_XN},                      // [P]
  {"Log Buffer",        0x9FFF7000, 0x00008000, AddMem, SYS_MEM, SYS_MEM_CAP, RtData, WRITE_BACK_XN},                      // [P]
  {"Info Blk",          0x9FFFF000, 0x00001000, AddMem, SYS_MEM, SYS_MEM_CAP, RtData, WRITE_BACK_XN},                      // [P]
  {"Display Reserved",  0xA0000000, 0x02400000, AddMem, MEM_RES, SYS_MEM_CAP, Reserv, WRITE_THROUGH_XN},                   // [L] cont_splash + dfps
  {"Kernel",            0xA2400000, 0x08000000, AddMem, SYS_MEM, SYS_MEM_CAP, Conv,   WRITE_BACK_XN},                      // [P]
  {"DXE Heap",          0xAA400000, 0x05C00000, AddMem, SYS_MEM, SYS_MEM_CAP, Conv,   WRITE_BACK_XN},                      // [?] moved: kiev's 0xB1000000 is Samsung sec_debug
  {"UH TIMA",           0xB0200000, 0x00E00000, AddMem, MEM_RES, UNCACHEABLE, Reserv, UNCACHED_UNBUFFERED_XN},             // [S] fastuh + tima + kaslr
  {"SEC Debug",         0xB1000000, 0x00200000, AddMem, MEM_RES, UNCACHEABLE, Reserv, UNCACHED_UNBUFFERED_XN},             // [S]
  {"SEC Log",           0xB1200000, 0x00200000, AddMem, MEM_RES, SYS_MEM_CAP, Reserv, UNCACHED_UNBUFFERED_XN},             // [P] sec_log, shown as /proc/last_kmsg
  {"SEC Debug 2",       0xB1400000, 0x00500000, AddMem, MEM_RES, UNCACHEABLE, Reserv, UNCACHED_UNBUFFERED_XN},             // [S]
  {"SEC Plog",          0xB1900000, 0x00200000, AddMem, MEM_RES, UNCACHEABLE, Reserv, UNCACHED_UNBUFFERED_XN},             // [S]
  {"Ramoops",           0xB1B00000, 0x00100000, AddMem, MEM_RES, UNCACHEABLE, Reserv, UNCACHED_UNBUFFERED_XN},             // [S]
  {"UH Heap",           0xB2000000, 0x00E00000, AddMem, MEM_RES, UNCACHEABLE, Reserv, UNCACHED_UNBUFFERED_XN},             // [P] fastuh_heap
  {"DBI Dump",          0xB3000000, 0x01400000, AddMem, SYS_MEM, SYS_MEM_CAP, RtData, WRITE_BACK_XN},                      // [?] moved: kiev's 0xAFAA0000 overlaps fastuh
  {"QTEE",              0xC0000000, 0x00430000, AddMem, MEM_RES, UNCACHEABLE, Reserv, UNCACHED_UNBUFFERED_XN},             // [K]
  {"TZ Removed",        0xC0430000, 0x012D0000, AddMem, MEM_RES, UNCACHEABLE, Reserv, UNCACHED_UNBUFFERED_XN},             // [L] rest of removed_region
  {"TZApps",            0xC1700000, 0x04700000, AddMem, MEM_RES, UNCACHEABLE, Reserv, UNCACHED_UNBUFFERED_XN},             // [P]
  {"Modem Shared",      0xD0000000, 0x06000000, AddMem, MEM_RES, UNCACHEABLE, Reserv, UNCACHED_UNBUFFERED_XN},             // [S]
  {"RMTFS",             0xEFE01000, 0x00600000, AddMem, MEM_RES, UNCACHEABLE, Reserv, UNCACHED_UNBUFFERED_XN},             // [?] address used by Fairphone 4 and gauguin
  {"SEC RDX",           0x100000000, 0x0AD00000, AddMem, MEM_RES, UNCACHEABLE, Reserv, UNCACHED_UNBUFFERED_XN},            // [P] sec_debug_rdx_bootdev
