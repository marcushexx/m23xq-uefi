# UEFI i natywny Linux ARM64 na Galaxy M23 5G (SM-M236B, m23xq)

Polecenia uruchamiaj w bashu (Linux lub WSL2), w folderze z tym plikiem, chyba że napisano inaczej.
`adb` w WSL2 zwykle nie widzi telefonu. Używaj wtedy `adb.exe` z Windows, składnia jest ta sama.

## Stan wyjściowy

| Element | Stan (grudzień 2026) |
|---|---|
| Port UEFI dla M23 | Nie znalazłem żadnego. Ten jest eksperymentalny i nieuruchomiony na telefonie. |
| SM7225 w Mu-Silicium | Jest: `Silicon/Qualcomm/BitraPkg` |
| Szablon urządzenia | `kiev` (Moto G 5G, SM7225): w UEFI działa ekran, UFS, karta SD i przyciski. "Linux Boot" ma status ❌. |
| `gauguin` | Nie ma go w Mu-Silicium. Osobny port `lvyufeng/uefi-gauguin` jest wczesny i służy do startu XNU. |
| `bitra` (Realme GT Neo 2) | Pułapka: używa `BitraPkg`, ale mapa pamięci i DTB są od układu `kona`. Nie kopiuj. |
| Mainline na SM7225 | Działa: Fairphone 4 w głównym jądrze, `gauguin-mainline` na Linuksie 7.4 |
| Linux na samym M23 | `Karoid/pmos-m23xq-server`: Alpine na jądrze 4.19 Samsunga, bez UEFI, sprawdzony na SM-M236L |

Najbardziej ryzykowny krok to przejście UEFI → Linux, bo nie działa jeszcze na `kiev` ani na Samsungu A52 (`a52q`).

## Stan prac (29.12.2026)

**Teraz na telefonie (30.12.2026): pełny Windows 11 Home 23H2 ARM64 i UEFI v38.** Działają: pamięć wewnętrzna, 8 rdzeni z regulacją taktowania, dotyk, bateria, klawiatura USB, Direct3D 10 na Adreno 619 w wybranych programach. Nie działają: Wi-Fi, Bluetooth, dźwięk, modem, obracanie ekranu, czytnik palca. Regulacja jasności (`port/m23bl`, `jasnosc.cmd`, własny suwak) działa na M23 według użytkownika. Starsze wpisy poniżej opisują wcześniejsze etapy; Debian jest skasowany.

- Obracanie: podstawowy sterownik ekranu Microsoftu go nie ma, potrzebny własny sterownik ekranu. Automatyczne obracanie wymagałoby też czujnika, który obsługuje osobny procesor (ADSP).
- Wi-Fi i Bluetooth: jeden układ WCN3990. Wi-Fi idzie przez modem, Bluetooth przez UART `0x98c000`. Dla Windows nie ma gotowych sterowników.
- Czytnik palca: ET528, obraz odbiera zabezpieczona część systemu Samsunga (TrustZone).

**Pulpit to teraz Phosh (29.12.2026), XFCE usunięte.** Konfiguracja: `debian/pulpit/phosh.sh` (`setup.sh` i `dotyk.sh` dotyczyły XFCE i nie są już używane). Start bez blokady ekranu, bo konto nie ma hasła. Podgląd z PC: `tools/pulpit.ps1` (wayvnc).

**Akceleracja działa: Adreno 619 (FD619), glmark2 224 pkt wobec 26 na procesorze.** GPU tylko rysuje, obraz nadal wysyła simpledrm (`msm.separate_gpu_kms=1` w GRUB-ie). Firmware pochodzi z telefonu i nie wolno go rozpowszechniać: `a615_zap.*` z partycji `apnhlos`, `a619_gmu.bin` z `vendor`; `a630_sqe.fw` z pakietu `firmware-qcom-soc`. Obszar zap musi zostać pod `0xf0d00000` jak w mainline: adres Samsunga `0x8b715400` TrustZone odrzuca (-22). Pliki startowe wgrywa `tools/install_boot.sh`; w GRUB-ie jest zapasowa pozycja „Debian 13 bez akceleracji”.

**Przyciski i wygaszanie ekranu w Linuksie działają.** Zasilanie i głośność: PM6350 w DTS. Podświetlenie: KTZ8864B na `i2c8` (0x11), moduł `port/m23_backlight/`, wartości rejestrów z jądra Samsunga. `port/patch_sysfb_blank.py` gasi je razem z obrazem. Ekran gaśnie po 2 minutach bez dotyku. Blokada ekranu na PIN jest włączona, PIN zmienia `tools/ustaw-pin.ps1`. Gdyby zawiodła, zostaje SSH przez USB na konto root.

**UEFI v6 to ostatnia wersja używana z Debianem.** Od v5 przycisk zasilania zatwierdza, ale Volume Up nie otwierał menu, bo BDS czyta klawisze raz na sekundę. UEFI v6 (`uefi-m23xq-v6.img`, `port/patch_bootmenu.py`) czyta je co 20 ms, a Volume Down działa zapasowo. Wgrane 29.12.2026, Debian przez nie startuje. Volume Up czeka na sprawdzenie palcem.

**Dotyk działa (29.12.2026).** Kontroler: Novatek NT36672C na SPI (GPIO 45/46/56, CS 57, przerwanie 22), panel Tianma.

- Własny moduł `port/m23_nvt_ts/` (protokół według sterownika GPL Samsunga), budowany przez `tools/build_ts.sh`. Po zmianie jądra trzeba go zbudować ponownie.
- Układ nie ma własnej pamięci: sterownik przy każdym starcie wgrywa `firmware/nt36672_m23xq_tianma.bin`, wycięty z kopii `backup/boot.img`. To plik producenta, nie publikuj go.
- Nowy DTB instaluje `tools/install_dtb.sh`, restart z PC robi `tools/m23-reboot.sh`. Klawiaturę ekranową i pojedyncze stuknięcie ustawia `debian/pulpit/dotyk.sh`.

**Pulpit XFCE działa na ekranie telefonu (29.12.2026).** Konfiguracja: `debian/pulpit/setup.sh`, automatyczne logowanie jako `m23`, skala 2x, rysowanie procesorem.

- Czarny ekran w Debianie: Linux wyłączał zasilanie i zegary układu obrazu, bo żaden sterownik ich nie używał. W DTS wyłączone są `dispcc` i `mmss_noc`, a framebuffer trzyma domenę CX. Poprzedni plik leży na `cache` jako `m23xq-old.dtb`.
- Podgląd i sterowanie z PC: `tools/pulpit.ps1`. Polecenia: `tools/m23-ssh.sh`; z `NET=1` `apt` na telefonie korzysta z internetu komputera.
- `cache-linux.img` na PC ma jeszcze stary DTB: przed ponownym wgraniem trzeba go przebudować (`tools/make_boot_fat.sh`).

**Debian 13 działa na telefonie (29.12.2026).** Zainstalowany na `userdata` (Android skasowany), jądro 7.4 na `cache`, UEFI v4 na `boot`. Stan systemu: `running`, 8 rdzeni, 107 GB na dysku.

- Logowanie: `ssh -i debian/m23_ssh_key root@172.16.42.1` albo konsola szeregowa USB (root bez hasła). Konta `root` i `m23` nie mają hasła. Klucza nikomu nie wysyłaj.
- Jądro przyjmuje zapis tylko na `cache` i `userdata` (`m23_rw=` w `boot/grub-cache.cfg`, łata `port/patch_sd_ro.py`). Sprawdzone: zapis na `optics` odrzucony, efs/modem/persist/abl zgodne z kopią.
- System powstał przez `debootstrap` (pakiety na PC, drugi etap w TWRP) + `debian/overlay` + `debian/configure.sh`. `tools/make_debian.sh` i `tools/flash_debian.sh` (wariant z emulatorem) nie zostały sprawdzone do końca.
- Telefon nie ma działającego zegara RTC w Linuksie: po starcie bez internetu data jest zła.
- Powrót do Androida wymaga `backup/boot.img`, `backup/cache.img` i sformatowania danych w TWRP; dane Androida przepadły.

**Linux 7.4 działa na telefonie (29.12.2026).** Łańcuch: UEFI v4 na `boot` → GRUB z partycji `cache` (FAT16) → jądro → mały system w RAM z konsolą USB. Działają: ekran, 8 rdzeni, USB (port szeregowy). Pamięć wewnętrzna (UFS) działa tylko do odczytu. Nie działają jeszcze: dotyk, Wi-Fi, GPU, dźwięk, modem.

- `uefi-m23xq-v4.img`: UEFI z odczytem pamięci wewnętrznej; `DiskIoReadOnlyDxe` odrzuca zapisy.
- `cache-linux.img`: obraz partycji `cache`, budowany przez `tools/make_boot_fat.sh`, wgrywany przez `tools/flash_cache.sh` (cofnięcie: `flash_cache.sh backup/cache.img`).
- `port/patch_sd_ro.py`: łata jądra odrzucająca zapisy na UFS; wyłącza ją dopiero `m23_storage_rw` w linii poleceń. 13 partycji (m.in. efs, sec_efs, modemst, persist, xbl) odczytanych w Linuksie zgadza się z kopią.
- `tools/m23-console.ps1 "polecenie"`: polecenia w Linuksie przez kabel USB, bez hasła.
- `port/m23_seclog.c`: konsola jądra zapisująca log do pamięci Samsunga (`m23_seclog` w linii poleceń); po resecie czyta go `tools/uefi_log.py`.
- Pierwszy start jądra kończył się resetem `TZBSP_ERR_FATAL_XPU_VIOLATION`: sterownik GPIO czytał piny TrustZone. Rozwiązanie: `gpio-reserved-ranges = <13 4>, <86 2>`.
- UEFI zgłasza rejestry LLCC (`0x09200000`) jako RAM; device tree blokuje je przez `no-map`. Do poprawy w mapie UEFI.
- Starsze wpisy poniżej opisują wcześniejsze etapy.


- Kopia partycji z Twojego telefonu (M236BXXSEEZB1) jest w `backup/`, sumy są zgodne. **Nie udostępniaj jej:** `efs`, `sec_efs` i `modemst*` zawierają IMEI i kalibrację. Trzymaj drugą kopię poza tym komputerem.
- Mapa pamięci jest poprawiona według `live.dts` i `uefiplat.cfg` z Twojego `xbl`.
- UEFI jest skompilowane (Mu-Silicium `afbb34f`, DEBUG), gotowy obraz to `uefi-m23xq.img`.
- **Pierwszy start:** ABL przyjął obraz i oddał sterowanie, UEFI wypisało log na ekran i po ok. 2 s telefon się zresetował (`TZBSP_ERR_FATAL_RPM_ERR`, dwa razy tak samo). Przyczyna: sterowniki z `kiev` wymagają modułów Motoroli, których port nie zawiera (`ASSERT BootFlagsLib.c +28`, log w `uefi-log-1.txt`).
- `uefi-m23xq-log.img` to ta sama wersja z kopią logu w buforze `sec_log` Samsunga (`0xB1200000`). Po próbie wejdź do TWRP i uruchom `python tools\uefi_log.py`. Ten sposób działa.
- `uefi-m23xq-v2.img` używa sterowników wyjętych z Twojego `xbl` (`tools/extract_drivers.py`) zamiast tych z `kiev` i nie zawiera sterownika ładowania Motoroli (M23 ma układ `sm5714`). Na telefonie załadował ok. 60 sterowników i padł na `PILDxe`, który próbuje wczytać ABL z pamięci wewnętrznej (`uefi-log-2.txt`). Sterowników nie rozpowszechniaj, to kod Qualcomma i Samsunga.
- `uefi-m23xq-v3.img` nie ma już `PILDxe`, `PILProxyDxe` ani `ADSPDxe`. **Uruchomiony: dochodzi do wyboru systemu.**
- Plan bez karty SD: test Linuksa z partycji `cache` (po kopii), a pełny system na `userdata` dopiero później. Zmienne UEFI są tylko w RAM (`PcdEmuVariableNvModeEnable = TRUE`).
- `adb reboot` z TWRP wraca do recovery. Do startu z `boot` użyj `adb shell twrp reboot system` albo Reboot → System.
- Etapy 1 i 2 są zrobione, etap 3 trwa.
- W WSL źródła są w `~/Mu-Silicium`, a środowisko włączasz przez `. ~/m23-tools/env.sh`. Narzędzia działają bez roota.

## Zasady bezpieczeństwa

- Zapisujesz **tylko partycję `boot`**. TWRP zostaje w `recovery` i jest drogą powrotu.
- Nigdy nie zapisuj: `efs`, `sec_efs`, `modemst1`, `modemst2`, `fsc`, `fsg`, `persist`, `xbl`, `abl`, `tz`, `hyp` ani PIT.
- Nie blokuj ponownie bootloadera, gdy masz niestandardowe obrazy.
- Skrypt portu domyślnie **usuwa `UFSDxe`**, więc UEFI nie ma sterownika pamięci wewnętrznej. System startuje z karty SD.
- Pomiń poradnik Project Silicium "Modding UFS" dla Samsungów. Zmienia tablicę partycji i sam ostrzega przed uceglaniem.
- Nie uruchamiaj w UEFI opcji Mass Storage po włączeniu UFS, jeśli nie masz pełnej kopii.

---

## Etap 1. Kopie i mapa pamięci

### 1.1 Kopia zapasowa (telefon w TWRP)

W Windows robi to jeden skrypt: `powershell -ExecutionPolicy Bypass -File tools\kopia-twrp.ps1`. Wersja ręczna:

```bash
mkdir -p backup && cd backup
adb shell 'ls -l /dev/block/by-name/' | tee by-name.txt
for p in boot recovery dtbo vbmeta xbl abl efs sec_efs modemst1 modemst2 fsc fsg persist; do
  adb shell "[ -e /dev/block/by-name/$p ]" || { echo "brak: $p"; continue; }
  adb shell "dd if=/dev/block/by-name/$p of=/tmp/$p.img bs=1M 2>/dev/null"
  adb pull /tmp/$p.img . && adb shell "sha256sum /tmp/$p.img; rm /tmp/$p.img"
done
sha256sum *.img
cd ..
```

**Weryfikacja:** sumy z telefonu i z PC są takie same. `backup/boot.img` musi być obrazem, z którym telefon teraz startuje. Trzymaj też paczkę firmware (AP/BL/CP/CSC) dla Odina, z tą samą wersją bootloadera (BIT).

### 1.2 Nagłówek i DTB

```bash
python3 tools/pack_boot.py --stock backup/boot.img --info --extract-dtb stock.dtb
```

Oczekiwane według drzewa LineageOS: `header_version 0x2`, `page_size 0x1000`, `kernel_addr 0x8000`, `ramdisk_addr 0x2000000`, `tags_addr 0x1e00000`. Liczą się wartości z Twojego telefonu i to one trafią do obrazu.
Odpowiednik w Magisku: `magiskboot unpack -h backup/boot.img`.

### 1.3 Scalony device tree z działającego telefonu

To lepsze źródło niż ręczne składanie `dtb` i `dtbo`, bo zawiera wynik pracy bootloadera.

```bash
sudo apt install device-tree-compiler
adb pull /sys/firmware/fdt live.dtb
dtc -I dtb -O dts -o live.dts live.dtb 2>/dev/null
adb shell cat /proc/iomem > iomem.txt
grep -nE 'memory@|ramoops|splash|sec_debug|hdm|fastuh|tima|interrupt-controller@17a|panel_name|NT36672' live.dts
```

### 1.4 Adresy do porównania

Odczytane z Twojego telefonu. Źródła jądra Samsunga podają mniejszy region TrustZone i ADSP oraz nie mają `fastuh_heap`.

| Zasób | Adres | Rozmiar |
|---|---|---|
| Początek RAM | `0x80000000` | 989 MiB (`0x80000000`), 1 GiB (`0xC0000000`), 2 GiB (`0x100000000`) |
| Bufor ekranu (`cont_splash`) | `0xA0000000` | `0x2300000` |
| Dane DFPS | `0xA2300000` | `0x100000` |
| HDM (Samsung) | `0x9FB00000` | `0x1000` |
| Hiperwizor `fastuh` | `0xB0200000` | `0x200000` |
| TIMA / KASLR | `0xB0C00000` / `0xB0FFF000` | `0x100000` / `0x1000` |
| `sec_debug` / `ss_plog` | `0xB1000000` / `0xB1900000` | `0x900000` / `0x200000` |
| **ramoops** | **`0xB1B00000`** | `0x100000` |
| `fastuh_heap` | `0xB2000000` | `0xE00000` |
| ADSP | `0x84800000` | `0x4000000` |
| TrustZone (`removed_region`) | `0xC0000000` | `0x5E00000` |
| RDX (`sec_debug_rdx_bootdev`) | `0x100000000` | `0xAD00000` |
| Pamięć współdzielona modemu | `0xD0000000` | `0x6000000` |
| GICv3 GICD / GICR | `0x17A00000` / `0x17A60000` | `0x10000` / `0x100000` |
| SMMU aplikacji / GPU | `0x15000000` / `0x03D40000` | `0x100000` / `0x10000` |
| UFS / microSD / USB | `0x01D84000` / `0x08804000` / `0x0A600000` | |

Mainline podaje ramoops pod `0xFFC00000`. Na M23 to zły adres.
Panel ma 1080×2408 i kontroler NT36672C w dwóch wersjach: CSOT lub Tianma. Twój ma **Tianmę** (`TL066FVMC02`).

---

## Etap 2. Budowa UEFI

Gdy NuGet zgłasza `CERTIFICATE_VERIFY_FAILED` przy `mu_nasm`, Mono nie ma listy certyfikatów. Po zwykłej instalacji `mono-devel` z `apt` powinno to działać.

### 2.1 Źródła

Repozytorium z submodułami to około 5 GB. W WSL2 trzymaj je w `~`, nie w `/mnt/c`.
**Uwaga:** `setup_env.sh -p apt` wykonuje też `apt full-upgrade` całego systemu. Polecenie niżej instaluje same pakiety.

```bash
sudo apt install -y git mono-devel build-essential lld uuid-dev nasm gcc-aarch64-linux-gnu \
  python3 python3-pip python3-venv python3-git gettext clang llvm curl
git clone --recursive https://github.com/Project-Silicium/Mu-Silicium.git ~/Mu-Silicium
python3 -m venv ~/mu-venv && . ~/mu-venv/bin/activate
pip install -r ~/Mu-Silicium/pip-requirements.txt
```

### 2.2 Utworzenie portu

```bash
python3 tools/extract_drivers.py backup/xbl.img ~/Mu-Silicium   # sterowniki z Twojego xbl
python3 tools/setup_port.py ~/Mu-Silicium
cp stock.dtb ~/Mu-Silicium/Resources/DTBs/m23xq.dtb
```

Skrypt kopiuje `kievPkg` do `Platforms/Samsung/m23xqPkg` i zmienia:

| Plik | Zmiana |
|---|---|
| `m23xq.dsc` | 1080×2408, nowy GUID, nazwy Samsung / SM-M236B |
| `DXE.inc`, `APRIORI.inc` | usunięte sterowniki Motoroli (`MbmPkg`) i `UFSDxe` |
| `MemoryMapLib.c` | region DDR z `port/ddr_regions.inc` |
| `Resources/Configs/m23xq.toml` | `UEFI FD` = `0x9FC00000`, 3 MiB |

`.fdf` nie wymaga zmian poza nazwą. Adres i rozmiar FD biorą się z `.toml`.
ACPI pomijamy, bo jest potrzebne Windowsowi. Linux dostanie DTB z bootloadera.

### 2.3 Kontrola mapy pamięci

```bash
python3 tools/check_memmap.py \
  ~/Mu-Silicium/Platforms/Samsung/m23xqPkg/Library/MemoryMapLib/MemoryMapLib.c \
  --toml port/m23xq.toml --dts live.dts
```

Musi zakończyć się `OK`. To ważne, bo `RamManagerDxe` oddaje **każdą lukę** w mapie jako wolny RAM.
Mapa z `kiev` umieszcza `DXE Heap` pod `0xB1000000`, czyli na regionach debugowania Samsunga, a `DBI Dump` na `fastuh`. Dlatego oba regiony są przesunięte.
Jeśli `--dts` zgłosi brak, dopisz region do `port/ddr_regions.inc` i do `MemoryMapLib.c`.

### 2.4 Mapa z Twojego własnego XBL

`uefiplat.cfg` z `xbl` to najlepsze źródło układu regionów UEFI. Porównaj go z `ddr_regions.inc` **przed pierwszym flashowaniem**, zwłaszcza wiersze oznaczone `[K]` i `[?]`. **Dla Twojego telefonu to już zrobione.** W tej wersji `xbl` plik leży nieskompresowany.

```bash
git clone https://github.com/MSMTools/UEFIReader.git ~/UEFIReader    # wymaga .NET SDK
dotnet build ~/UEFIReader/UEFIReader.sln
UR=$(find ~/UEFIReader -path '*bin*' -name 'UEFIReader.dll' | head -1)
dotnet "$UR" backup/xbl.img m23-uefi
find m23-uefi -iname '*uefiplat*' -exec cat {} +
```

### 2.5 Kompilacja i pakowanie

```bash
D=$PWD
(cd ~/Mu-Silicium && python3 build_uefi.py -d m23xq -r DEBUG)
python3 "$D/tools/pack_boot.py" --stock "$D/backup/boot.img" \
  --kernel ~/Mu-Silicium/Build/m23xqPkg/m23xq-kernel \
  --ramdisk ~/Mu-Silicium/Resources/ramdisk --out "$D/uefi-m23xq.img"
```

Nie flashuj pliku `Mu-m23xq.img`, który tworzy sama kompilacja: ma domyślne adresy i rozmiar strony z `mkbootimg`. `pack_boot.py` przejmuje nagłówek, cmdline i DTB z Twojego obrazu.

**Weryfikacja:** `python3 tools/pack_boot.py --stock uefi-m23xq.img --info` pokazuje te same adresy co w 1.2.

### 2.6 Sterowniki z M23 (druga iteracja)

Pierwsza kompilacja używa binariów z `kiev`: ten sam SoC, ale inna płyta. Gdy ekran działa, a przyciski lub SD nie, przygotuj własny zestaw:

1. Skopiuj wynik UEFIReadera do `~/Mu-Silicium/Binaries/m23xq/` i uporządkuj go przez `Binaries/clean_up.py`.
2. Porównaj ścieżki z listą w `DXE.inc`. Brakujące pliki `.inf` usuń z `DXE.inc` i `APRIORI.inc`.
3. Usuń `Platforms/Samsung/m23xqPkg` i uruchom `setup_port.py ~/Mu-Silicium` (sterowniki z M23 są teraz domyślne).
4. Wzorem dla sterowników Samsunga (`CcicDxe`, `MuicDxe`, `ChgDxe`) jest `Platforms/Samsung/a52qPkg/Include/DXE.inc`.

---

## Etap 3. Pierwszy start UEFI

Twoja wiadomość urwała się na "Pierwszy start UEFI i debugowanie: - W", więc ten i następny etap ułożyłem według celu opisanego na początku.

### 3.1 Flashowanie

Samsung nie ma `fastboot boot`, więc obraz trzeba zapisać. Telefon w TWRP:

```bash
adb push uefi-m23xq.img /tmp/
adb shell 'dd if=/tmp/uefi-m23xq.img of=/dev/block/by-name/boot bs=1M && sync'
S=$(stat -c %s uefi-m23xq.img); sha256sum uefi-m23xq.img
adb shell "head -c $S /dev/block/by-name/boot | sha256sum"
```

Sumy muszą być zgodne. Dopiero wtedy `adb reboot`.

**Powrót:** wyłącz telefon (Vol Down + Power przez ok. 7 s), wejdź do TWRP (Vol Up + Power, kabel USB podłączony do PC) i wykonaj:

```bash
adb push backup/boot.img /tmp/
adb shell 'dd if=/tmp/boot.img of=/dev/block/by-name/boot bs=1M && sync'
```

Gdy TWRP nie startuje: Download Mode (Vol Up + Vol Down i podłączenie kabla) oraz stockowy `boot.img` przez Odin.

### 3.2 Co widać na ekranie

Oczekiwany wynik to logo Mu, a potem "No Operating System Found!". Vol Up w trakcie startu otwiera menu.

| Objaw | Prawdopodobna przyczyna | Co zrobić |
|---|---|---|
| Komunikat o podpisie, powrót do Download Mode | vbmeta | Sprawdź, czy vbmeta ma wyłączoną weryfikację. |
| Logo Samsunga wisi | BootShim lub SEC nie ruszył | Porównaj nagłówek (1.2), potem adres FD z `uefiplat.cfg`. |
| Bootloader odrzuca lub nie uruchamia obrazu | Stockowe jądro nie jest skompresowane, a UEFI jest w gzip | Ustaw `kernel_compression = "none"` w `m23xq.toml` i skompiluj ponownie. |
| Natychmiastowy restart | Dostęp do chronionej pamięci | Uruchom `check_memmap.py --dts`, porównaj `uefiplat.cfg`. |
| Tekst jest skośny lub powielony | Zły stride lub format | Sprawdź szerokość 1080 i 32 bity na piksel. |
| Obraz jest, potem gaśnie | Wysokość obszaru lub sterownik | Spróbuj `PcdFrameBufferHeight` 2248. Na `gauguin` działało 2248 mimo panelu 2400. |
| Log staje na "Loading driver X" | Sterownik nie pasuje do płyty | Usuń X z `DXE.inc` i `APRIORI.inc` albo weź wersję z M23. |
| `Failed to Configure MMU` | Region niewyrównany do 4 KiB | `check_memmap.py` |

Zmieniaj jedną rzecz na raz i nagrywaj ekran wideo. Po restarcie zajrzyj w TWRP do `/proc/last_kmsg` i `/sys/fs/pstore/`. Mogą tam zostać logi bootloadera.

**Kryterium przejścia dalej:** UEFI stoi stabilnie co najmniej 5 minut, a w menu widać kartę SD.

---

## Etap 4. Linux z karty SD

### 4.1 Jądro

```bash
sudo apt install -y gcc-aarch64-linux-gnu bison flex bc libssl-dev libelf-dev cpio xz-utils patch
D=$PWD
git clone https://github.com/yao140514/gauguin-mainline.git ~/gauguin
(cd ~/gauguin && bash scripts/build-gauguin.sh 7.4)
cp boot/sm7225-samsung-m23xq.dts ~/gauguin/linux-7.4/arch/arm64/boot/dts/qcom/
make -C ~/gauguin/linux-7.4 ARCH=arm64 CROSS_COMPILE=aarch64-linux-gnu- qcom/sm7225-samsung-m23xq.dtb
```

To kod osoby trzeciej, którego nie audytowałem. Przejrzyj `scripts/build-gauguin.sh` przed uruchomieniem. Powstałego tam `out/boot.img` **nie flashuj**, bo jest dla Xiaomi.
Konfiguracja ma wbudowane EFI stub, simpledrm, ext4, SDHCI oraz GCC i pinctrl dla SM6350. Zwykły `defconfig` arm64 nie włącza jawnie dwóch ostatnich.

### 4.2 Obraz karty (Debian 13)

Praca na pliku obrazu wyklucza pomyłkę z dyskiem PC.

```bash
sudo apt install -y debootstrap qemu-user-static binfmt-support gdisk dosfstools
truncate -s 6G m23-sd.img
sgdisk -n1:0:+512M -t1:ef00 -c1:ESP -n2:0:0 -t2:8300 -c2:m23root m23-sd.img
L=$(sudo losetup -fP --show m23-sd.img); echo "$L"
sudo mkfs.vfat -F32 -n M23ESP ${L}p1
sudo mkfs.ext4 -L M23ROOT ${L}p2
R=/mnt/m23; sudo mkdir -p $R && sudo mount ${L}p2 $R
sudo debootstrap --arch=arm64 --include=grub-efi-arm64-bin,grub-common,openssh-server,sudo,network-manager \
  trixie $R https://deb.debian.org/debian
sudo mkdir -p $R/boot/efi && sudo mount ${L}p1 $R/boot/efi
K=~/gauguin/linux-7.4/arch/arm64/boot
sudo cp $K/Image $K/dts/qcom/sm7225-samsung-m23xq.dtb boot/grub.cfg $R/boot/
```

### 4.3 GRUB

```bash
sudo mkdir -p $R/boot/efi/EFI/BOOT
sudo chroot $R grub-mkstandalone -O arm64-efi -o /boot/efi/EFI/BOOT/BOOTAA64.EFI \
  "boot/grub/grub.cfg=/boot/grub.cfg"
printf 'PARTLABEL=m23root / ext4 defaults,noatime 0 1\nPARTLABEL=ESP /boot/efi vfat umask=0077 0 2\n' | sudo tee $R/etc/fstab
echo m23 | sudo tee $R/etc/hostname
sudo mkdir -p $R/var/log/journal
sudo chroot $R passwd
sudo umount $R/boot/efi $R && sudo losetup -d $L
```

`grub.cfg` jest wbudowany w `BOOTAA64.EFI`. Po jego zmianie powtórz `grub-mkstandalone`.
Zapisz `m23-sd.img` na kartę w Raspberry Pi Imager lub balenaEtcher. **Cała zawartość karty zostanie skasowana.**

**Wariant systemd-boot:** skopiuj na ESP `systemd-bootaa64.efi` jako `EFI/BOOT/BOOTAA64.EFI`, a także `Image` i `.dtb`, po czym utwórz `loader/entries/m23.conf`:

```
title Linux ARM64 (M23)
linux /Image
devicetree /sm7225-samsung-m23xq.dtb
options root=PARTLABEL=m23root rootwait rw efi=noruntime earlycon=efifb console=tty0 clk_ignore_unused pd_ignore_unused regulator_ignore_unused
```

### 4.4 Start i diagnoza

Włóż kartę i uruchom telefon. Pierwszy wpis GRUB-a to start diagnostyczny.

| Miejsce zatrzymania | Znaczenie | Co zrobić |
|---|---|---|
| Brak GRUB-a | UEFI nie widzi SD albo ESP | Sprawdź listę urządzeń w menu i `SdccDxe` (2.6). |
| `EFI stub: Exiting boot services`, potem cisza | Znany problem tej klasy portów | Sprawdź `efi=noruntime`, DTB i mapę pamięci, w tym `fastuh`. |
| Log jądra i restart po stałym czasie | Watchdog lub TrustZone | Zanotuj ostatnią linię. Sprawdź `qcom_scm` i regulatory. |
| `Waiting for root device` | Jądro nie widzi SD | Sprawdź w `live.dts` węzeł `sdhci@8804000`: zasilanie L9E i L6E, wykrywanie karty na GPIO 94 (stan aktywny wysoki). |
| Ekran gaśnie w trakcie | Wyłączone zegary lub zasilanie MDSS | Muszą być `clk_ignore_unused`, `pd_ignore_unused` i `regulator_ignore_unused`. |

Dwa źródła logów: journal na karcie (`journalctl -D <mount>/var/log/journal` na PC) oraz `/sys/fs/pstore/` w TWRP po ciepłym restarcie. DTS ma ramoops w tym samym miejscu co jądro Samsunga.

**Kryterium sukcesu:** ekran `m23 login:`. Minimalny DTS nie ma jeszcze USB ani dotyku, więc na tym etapie się nie zalogujesz.

### 4.5 Kolejność dodawania sprzętu

1. USB w trybie gadget i SSH przez NCM, a potem host/OTG (PM7250B).
2. Przyciski i bateria.
3. Panel NT36672C przez MSM DRM. Sterowniki `gauguin` są punktem wyjścia, ale sekwencje startowe weź z DTS-a M23.
4. GPU Adreno 619, dotyk, Wi-Fi/BT (WCN3991, firmware z Twojego telefonu), audio (TFA98xx, WCD938x), modem.
5. Pamięć wewnętrzna dopiero na końcu i po pełnej kopii.

---

## Plan B

Jeśli etap 3 lub przejście do Linuksa utknie, użyj `boot.img` z jądrem zamiast UEFI:

- **Najszybciej do działającego systemu:** `Karoid/pmos-m23xq-server` (Alpine, jądro 4.19). Autor sprawdził tylko SM-M236L i ostrzega, że SM-M236B jest nietestowany.
- **Mainline bez UEFI:** ten sam kernel i DTS w `boot.img`. Bootloader może nałożyć na DTB overlay z `dtbo` Samsunga i je zepsuć. Start przez UEFI omija ten problem, bo DTB ładuje GRUB.

## Co sprawdzono, a czego nie

- Sprawdzone na PC: pełna kompilacja UEFI, zawartość obrazu (nagłówek i DTB ze stocka, FD pod `0x9FC00000`, 1080×2408, bez `UFSDxe`), 50 sprawdzeń regionów zastrzeżonych, kompilacja DTS z plikami Linuksa 7.4. Weryfikacja w Twoim `vbmeta` jest wyłączona (flagi = 2).
- **Niesprawdzone:** pełny start UEFI (na razie reset po ok. 2 s), kompilacja jądra, obraz karty SD.

## Źródła

- [Mu-Silicium](https://github.com/Project-Silicium/Mu-Silicium), [uefi-gauguin](https://github.com/lvyufeng/uefi-gauguin), [UEFIReader](https://github.com/MSMTools/UEFIReader)
- [Jądro Samsunga SM7225](https://github.com/samsung-sm7225/android_kernel_samsung_sm7225), [drzewo m23xq](https://github.com/samsung-sm7225/android_device_samsung_m23xq)
- [gauguin-mainline](https://github.com/yao140514/gauguin-mainline), [pmos-m23xq-server](https://github.com/Karoid/pmos-m23xq-server)

## Windows PE (uruchomione 29.12.2026)

Według użytkownika M23 pokazał niebieskie tło i okno `cmd`. To Windows PE 22621 (ARM64), nie pełny Windows 11. Klawiatury na USB nie sprawdzono. Debian został wcześniej skasowany.

| Partycja | Obraz | sha256 (początek) |
|---|---|---|
| `boot` | `uefi-m23xq-v14.img` | `a63d8626` |
| `cache` | `cache-linux.img` (GRUB, wpis Windows PE domyślny) | `18ead15c` |
| `userdata` | `winpe-m23-diag.img` | `470cb357` |

Co było potrzebne:

- **ACPI**: `port/acpi/DSDT.asl` (8 rdzeni i port USB), reszta tablic z Galaxy A52. Pamięć wewnętrzna celowo nieopisana, żeby Windows jej nie widział.
- **Mapa pamięci**: `LLCC0` (0x09200000) to rejestry kontrolera pamięci podręcznej, a mapa z Moto G 5G podawała je jako RAM. Windows zerował tam pierwszą wolną stronę i układ stawał. Poprawka: `port/ddr_regions.inc`.
- **Winload**: kod poprawek trafia do wolnego miejsca w `.text`, nie do nagłówka PE (`port/patch_winload.py`).

### Pełny Windows 11 (UEFI v28, zapisywany 29.12.2026, start na telefonie niesprawdzony)

- System: polski Windows 11 Home 23H2 ARM64 (22631.2861) z obrazu Microsoftu, bez instalatora. Aktywacja wymaga własnego klucza.
- `userdata`: cały system na NTFS, sektory 4096 B, zapis: `tools/flash_w11.sh --erase-userdata` (kasuje `userdata`).
- `cache`: `cache-win11.img` z GRUB, menedżerem startowym Windows i `boot/BCD-win11`, zapis: `tools/flash_cache.sh`. W menu są dwa wpisy: jeden rdzeń i wszystkie rdzenie.
- `boot`: `uefi-m23xq-v28.img`. Zna jądro WinPE (22621.1) i pełnego Windowsa (22621.2861).
- Tablica partycji `sda`: `tools/flash_gpt.sh windows` zmienia typ `userdata` na zwykłą partycję danych i ukrywa `modem` przed Windowsem. Żadna partycja nie zmienia położenia. Cofnięcie: `tools/flash_gpt.sh restore` (kopia w `backup/gpt`).
- Pierwszy start (29.12.2026): UEFI, menedżer startowy i jądro działają, potem błąd `0x7B` (brak dysku startowego, status `C0000034`). Raport pokazał `0x73`, bo pamięć zgubiła jeden bit; kod jądra przy `+4F5E44` potwierdza `0x7B`.
- Drugi start: `sda` ma już własny identyfikator GPT (wcześniej wszystkie sześć dysków miało ten sam), a błąd `0x7B` pozostał.
- Przyczyna odczytana z kodu `partmgr.sys`: ustawienie `SanPolicy=3` wyłącza też dysk startowy. Dokumentacja Microsoftu mówi o wyjątku dla niego, ale w tej wersji sterownika obejmuje on tylko komputery z pewnym wpisem w SMBIOS.
- Trzeci start z fabrycznym `SanPolicy=1` (`tools/patch_w11.sh`): nadal `0x7B`, więc blokada nie była jedyną przyczyną.
- UEFI v29 dopisało do raportu listę urządzeń. Czwarty start: `storufs`, wszystkie sześć dysków i dwa woluminy są na liście i nie mają kodu problemu, a mimo to `0x7B`. Jądro nie znajduje nazwy `\ArcName\...partition(34)`.
- UEFI v30 dopisuje, jakiej nazwy szuka jądro, dokąd ona prowadzi i które dyski z listy programu ładującego zostały dopasowane. Sprawdzone w emulatorze na atrapach funkcji jądra, na telefonie jeszcze nie.
- Ustawienia przygotowane wcześniej: szyfrowanie urządzenia jest wyłączone, a konfigurację da się przejść bez internetu.
- Ostrzeżenie: dysk startowy zawiera też `efs` i inne partycje Samsunga. W Windows nie używaj na nim `diskpart` ani Zarządzania dyskami i nie formatuj proponowanych partycji.

**Wynik v30 i przyczyna `0x7B`.** Windows zna dysk główny, ale nie istnieje nazwa `\Device\Harddisk0\Partition34` (`C0000034`). Z kodu `partmgr.sys` wynika, że porównuje on identyfikatory partycji na dysku i przy powtórce wyłącza cały dysk (powód 4, kolizja). Samsung dał ten sam identyfikator dziesięciu partycjom `sda`: `efs`, `sec_efs`, `bota`, `dqmdbg`, `keyrefuge`, `keydata`, `prism`, `optics`, `omr`, `spu`.

**Poprawka (zapisana na telefonie i odczytana, zadziałała: Windows 11 wystartował i doszedł do „Przygotowywanie”):** `tools/flash_gpt.sh windows` nadaje im osobne identyfikatory. Zmienia tylko tablicę partycji, nie ich zawartość. Powrót do oryginału: `tools/flash_gpt.sh restore`.

**Błąd konfiguracji `c0000452`.** Windows 11 zatrzymał się na „Instalator nie może skonfigurować systemu Windows”. W `C:\Windows\Panther\setuperr.log` jest `BCD: Failed to get system partition`: pliki startowe leżą na `cache`, ale partycja nie miała typu „EFI system”.

**Poprawka (zapisana na telefonie i sprawdzona, start jeszcze niesprawdzony):** `tools/flash_gpt.sh windows` zmienia typ `cache`, a `tools/restore_w11.sh --reset-userdata` przywraca czysty obraz Windows, zapisując tylko zmienione fragmenty.

**Drugi błąd konfiguracji `c0000098`.** Partycja startowa została znaleziona, ale `boot/BCD-win11` nie miał w kluczu `Description` wartości `System` i `TreatAsSystem` („File is not system store”). Dodane. Ten start działał na wszystkich 8 rdzeniach i doszedł do tego samego miejsca w 8 minut zamiast 17, więc wpis ze wszystkimi rdzeniami jest teraz pierwszy.

**Klawiatura w UEFI v31.** 5 V włączało się tylko przy ponownym przeszukaniu urządzeń i na 8 rdzeniach ta chwila przepadła. Teraz włącza je metoda `_UPC` portu, o którą pyta sterownik USB. Sprawdzone w symulacji.

**Wynik 29.12.2026 (według użytkownika): pełny Windows 11 Home 23H2 ARM64 doszedł do pulpitu na M23.** Start z pamięci telefonu, wpis „wszystkie rdzenie”. Zestaw działający: `uefi-m23xq-v33.img` (boot), `cache-win11.img` (cache), obraz Windows (userdata), tablica partycji `tools/flash_gpt.sh windows`. Nie działają: Wi-Fi, dźwięk, akceleracja grafiki. Niesprawdzone: usypianie, poziom baterii, ładowanie w Windows.

**UEFI v33: dozór zasilania portu USB (z v33 klawiatura działa, 29.12.2026).** Przy pierwszym starcie z v32 klawiatura nie dostała 5 V, a próby włączenia prądu kończyły się zaraz po starcie. Teraz Windows co 3 s pyta o temperaturę sztucznej strefy `TZ00`, a przy okazji `WTCH` ponawia włączenie prądu, wznawia wykrywanie akcesorium i po 12 s bez urządzenia wyłącza i włącza 5 V. Wpis `M23D0001` w Enum\ACPI: odpytania, wynik zasilania (1 = włączone, 3 = obce napięcie, 4 = brak akcesorium), cykle, porty 1 i 2, stan USB-C. Testy: `port/test_usb.c`.

**Zegar:** Windows na M23 startuje z datą z 2022 roku, więc `pnputil` odrzucił certyfikat z 2026. Przed instalacją trzeba ustawić datę (nowy `install.cmd` robi to sam).

**Kod 39 / 0xC0000018 przy ładowaniu sterownika:** jądro odrzuca sterownik z flagą `TSAWARE` (0x8000 w DllCharacteristics), którą `lld-link` ustawia domyślnie. Budować z `/tsaware:no`.

**UEFI v35 i v36: klawiatura USB nie świeci (według użytkownika), nie używać.** W TWRP ta sama klawiatura działa, więc sprzęt jest dobry. Najbardziej prawdopodobna przyczyna z logów: Windows odpytuje strefę TZ00 dużo rzadziej, niż prosi `_TZP` (v35: 5 sprawdzeń portu w 148 s), a od v35 port był sprawdzany tylko co trzeci raz. Gniazdo zgłaszało „brak akcesorium” (wynik 4) i nikt nie wznawiał szukania. v37: `_TMP` samo pracuje co sekundę przez 8 s i prosi o następny odczyt, a `PWON` od razu wznawia wykrywanie. **v37 działa na telefonie (według użytkownika: „działa perfekcyjnie”), to obecny działający zestaw.** Awaryjnie: v33 (bez baterii).

**GPU w Windows (tylko rozpoznanie, nic nie zainstalowano):** najbliższy sterownik to `qcdx7180` 27.20.1020.0 dla Adreno 618 (WOA-Project/Qualcomm-Reference-Drivers, `7180_CLS/200.0.32.0`, podpis Microsoft i Qualcomm ważny). Szuka ACPI `QCOM083A` i odwołuje się do `QCOM_PEPDriver` (zasilanie i zegary), PIL, SCM oraz interfejsu SMMU. Przejmuje też ekran, więc błąd grozi czarnym obrazem. Układ rozpoznaje po własnych kodach, a nie po surowym numerze; źródło kodu nieustalone. PEP z zestawu 7180 jest dla innego procesora, nie instalować go na M23.

**Skrót „TWRP” na pulpicie Windows (`port/m23twrp`, na telefonie jeszcze niesprawdzony).** `S:\m23\twrp-install.cmd` dodaje ikonę. Ikona ładuje `m23twrp.sys`, który zapisuje sygnał tak jak jądro Samsunga: rejestr PMIC `0x88F` (powód 1 = recovery) i IMEM `0x146AA65C` = `0x77665502`, a potem robi zwykły restart Windows.

**Test zasilania GPU w Windows (`port/m23gpu`).** Pierwsza próba na telefonie: etapy 1 i 2 przeszły bez zawieszenia, GPUCC odpowiada (CX `0x5FF4`, GX `0x222001`, oba wyłączone). Etap 3 stanął, bo zegar AHB w GPUCC rusza dopiero po włączeniu zasilania CX. Wersja 2 z poprawioną kolejnością przeszła na telefonie wszystkie 5 etapów (`M23_GPU_OK`): CX włączone (`0x80001FE0`), zegar GMU `0x4221`, licznik GMU `0x2F061` = 192609 na 10 ms (ok. 19,2 MHz), SMMU ID0 `0x48016605`. Zasilanie GX (część rysująca), firmware i samo rysowanie nie są jeszcze sprawdzone. Sterownik uruchamiany ręcznie przez `S:\m23\gpu.cmd` włącza w 5 etapach zegary i zasilanie CX, czyta licznik GMU (`0x03D7E220`, powinno wyjść ok. 192000 na 10 ms) i rejestry SMMU, potem wszystko przywraca. Ekranu ani napięcia GX nie rusza. Adreno 6xx nie ma znanego rejestru z numerem układu. Kopiowanie z TWRP: `tools/push_gpu.sh`.

**Test 2: część rysująca GPU (`port/m23gpu2`).** Na telefonie przeszedł wszystkie 9 kroków (`M23_GPU2_OK`): GMU wystartowało (`BABEFACE`), głosy `0x201` (GX i MX poziom 64), stan mocy `0x28`, GX `0xF8222000` (włączone), RBBM `1`, rejestr próbny oddaje oba zapisane wzory. `smmu_blad 0x400` to tylko pole formatu AArch64, nie błąd. Uśpienie GMU zwróciło `0` zamiast `0xF`, ale GX się wyłączyło (`zostalo 0`). Polecenia dla GPU i rysowanie nie są jeszcze sprawdzone. `S:\m23\gpu2.cmd` w 9 krokach startuje GMU z `a619_gmu.bin` (z partycji `vendor`, EROFS, wyciąg przez `dump.erofs --cat`; nie rozpowszechniać), włącza zasilanie GX i rdzenie, czyta RBBM i zapisuje rejestr próbny, potem wyłącza wszystko. GMU ma przez SMMU GPU dostęp tylko do 64 KB przydzielonej pamięci. Raz na uruchomienie Windows. Każdy krok trafia do `C:\m23gpu2\log.txt` przed wykonaniem.

**Własna droga do GPU w Windows.** Plan: mały sterownik jądra (kod startu z Linuksa) i na nim otwarty Vulkan z Mesy (Turnip), bez przejmowania ekranu. Pulpit Windows (DWM) nadal rysowałby procesor; zysk miałyby programy używające Vulkana. Portu Turnipa na Windows jeszcze nie sprawdzano.

**Test 3, wersja 1 na telefonie: `M23_GPU3_STOP`, błąd 0xD w kroku 9.** GMU zgłosiło awarię firmware (`oob_gpu 00800000`, bit CM3_FAULT) przy przywitaniu `GPU_SET`; uśpienie tym razem potwierdzone (`uspienie F`). Najbardziej prawdopodobna przyczyna: brak wiadomości HFI, które Linux wysyła GMU po starcie. Wersja 2 dodaje kroki 9 (INIT, wersja, tabela prędkości i napięć, przepustowość, TEST) i 10 (zegar 253 MHz). Na telefonie wersja 2 doszła do kroku 14: wiadomości HFI, zegar i `CP_ME_INIT` przeszły (krok 13 rusza dopiero po udanym kroku 12), po czym przy wyłączaniu nastąpił reset `TZBSP_ERR_FATAL_XPU_VIOLATION`; wyniku drugiego polecenia log nie zdążył zapisać.

**Test 3, wersja 3 na telefonie: `M23_GPU3_OK`, bez resetu.** GPU wykonało oba polecenia (`rptr C`, `gpu_wpis0/1 = 4D323347/50553031`), zegar zmierzony 0x40F9F = ok. 266 MHz (ustawione 253, pomiar przybliżony), GBIF zatrzymany (`3`), uśpienie `F`, `zostalo 0`. Najbardziej prawdopodobna przyczyna resetu: wstrzymywanie ruchu przez VBIF (`0x3080`), którego A619 nie ma (Linux: GBIF `0x3c45/0x3c46` dla wszystkiego poza A630). Wyłączanie przepisane w kolejności `a6xx_gmu_shutdown`, wyniki zapisywane do logu przed nim, 17 kroków. Symulacja 16/16.

**Sterownik WDDM (`port/m23wddm`, zbudowany i sprawdzony na komputerze, na telefonie jeszcze NIE):** sama część jądra, WDDM 1.3 bez ekranu (0 źródeł obrazu). Windows ma pokazać kartę „Adreno 619 (Galaxy M23)”, a ekran zostaje przy obecnym sterowniku. Budowa według otwartego przykładu Microsoftu (render-only-sample, licencja MIT). Pamięć karty: 1,75 MB okna GPU od 0x40000; polecenia są kopiowane pod 0x30000. Urządzenie `ROOT\M23WDDM`, bez zmian w UEFI.

- Ochrona przed pętlą restartów: podczas startu Windows sterownik odmawia (brak ulotnego klucza `HKLM\SOFTWARE\M23WddmGo`). Dopiero zadanie `M23WDDM` (20 s po starcie) tworzy klucz i włącza kartę. Plik `C:\m23wddm\proba.txt` zostaje po nieudanym starcie i blokuje następny; skasowanie go pozwala spróbować znowu.
- Zadanie powstaje dopiero, gdy trójkąty (`trojkat2.exe`, rysowane przez jądro grafiki Windows, D3DKMT) wyjdą bez błędów.
- Instalacja: `S:\m23\wddm.cmd`, usunięcie: `S:\m23\wddm-usun.cmd`. Log: `C:\m23wddm\log.txt`.
- Testy: `test_wddm.c` (51 przypadków, prawdziwy kod sterownika z udawanym jądrem grafiki), `gxtest.c` (start GPU).
- Pierwsza próba na M23: Windows przyjął sterownik, ale od razu zatrzymał kartę („zatrzymany” w logu), GPU nie było jeszcze włączane, bez crasha. Z kodu `dxgkrnl.sys` 22631 wynika, że karta WDDM 1.2+ musi zgłosić `SupportPerEngineTDR`, `SupportKernelModeCommandBuffer` i mieć w rejestrze niepuste `UserModeDriverName` (inaczej 0xC0000182). Wersja 2 ma wszystkie trzy oraz log pytań Windows; na telefonie jeszcze niesprawdzona.
- Czego nie da: bez części Direct3D pulpit, przeglądarka i gry nadal nie używają GPU. Potrzebna jest Mesa (d3d10umd + freedreno) i większe okno pamięci GPU niż 2 MB.

**Cel „zwykłe GPU” (rozpoznanie 30.12.2026, nic nie pobrano ani nie zbudowano).** Żeby pulpit, przeglądarka i gry same używały GPU, potrzebny jest sterownik WDDM: część jądra (`dispmprt.h`, `d3dkmddi.h`, `displib.lib` są w pobranym WDK) i część Direct3D w trybie użytkownika. Otwarta podstawa tej drugiej to `d3d10umd` w Mesa: jest w 26.0.0, w 26.3.0 już jej nie ma, więc trzeba wersji 26.0.x. Pod nią sterownik `freedreno` (Adreno) z Linuksa, do przeniesienia na Windows. Daje Direct3D 10; nowsze gry i tak potrzebowałyby Turnip + DXVK.

**WDDM, wersja 2 na telefonie:** GPU włączyło się w całości, ale przy pierwszej pracy z programu telefon się zawiesił. `DxgkCbSynchronizeExecution` zwróciło `C0000001`, więc Windows nie dowiedział się, że praca jest skończona. W dxgkrnl 22631 funkcja ta działa bez przerwania sprzętowego tylko wtedy, gdy klucz sterownika ma `SoftGPUAdapter`=1 (DWORD). **Wersja 3** dodaje ten wpis w INF, a przed włączeniem GPU sprawdza na żywo, czy powiadomienia działają. Testy na komputerze 52/52, na telefonie jeszcze niesprawdzona.

**WDDM, wersja 3 na telefonie: crash, ale krok dalej.** Próba powiadomienia i pierwsza praca pamięci przeszły; log urywa się na przygotowaniu pierwszego rysowania (`BuildPagingBuffer = 5`). Windows nie zapisał kodu awarii. `TZBSP_ERR_FATAL_XPU_VIOLATION` w `/proc/reset_history` pochodzi najpewniej ze starszych prób. **UEFI v38** pokazuje kod awarii także wtedy, gdy po niej uruchomiono TWRP (TWRP psuje tylko nagłówek zapisu w ramoops). **Sterownik, wersja 4** zapisuje każdy krok rysowania. Jedno i drugie na telefonie jeszcze niesprawdzone. Powrót: `uefi-m23xq-v37.img`.

**Przyczyna crasha wersji 3 (z ekranu UEFI v38 i kodu `dxgmms1` 22631).** Raport działa: błąd odczytu `C0000005`, adres `0xF7E3E030` (pojedyncze bity mogły zginąć przy restarcie). Wpis `SoftGPUAdapter` zmienia znaczenie `CpuTranslatedAddress`: Windows bierze go za wskaźnik na MDL i kopiuje numery stron od `+0x30` (`dxgmms1 +0x43FA8`), a sterownik podawał adres fizyczny. **Wersja 5** podaje MDL okna karty; test na PC odtwarza ten odczyt.

**WDDM, wersja 5 na telefonie: działa.** `M23_WDDM_OK`: 635 klatek przez Windows (`D3DKMTRender`), 635 zgłoszonych jako skończone, 109 sprawdzonych, 0 złych pikseli, średnio 12,7 kl./s, bez crasha. Zadanie `M23WDDM` ma włączać kartę po starcie; po restarcie sprawdzone przez użytkownika: trójkąty rysują się bez ponownej instalacji (12,6 kl./s, 0 złych pikseli). Menedżer zadań nie pokazuje pozycji GPU, a procesor widzi jako 0,80 GHz. Direct3D nadal brak, więc pulpit i gry nie korzystają z GPU.

**Taktowanie procesora w Windows (`port/m23cpu`, wersja 1 działa na M23).** Nasze ACPI nie opisuje taktowania, a Windows pokazuje 0,80 GHz. Sterownik używa układu OSM tak jak Linux (`qcom-cpufreq-hw`): czyta tabelę spod `0x18323000`/`0x18325800 + 0x110` i pisze tylko numer kroku do `+0x920`; częstotliwość i napięcie ustawia sprzęt. Podnosi po jednym kroku i mierzy prawdziwą prędkość, powyżej 75 °C zwalnia, od 85 °C wraca do prędkości początkowej. Uruchamianie: `S:\m23\cpu.cmd`, działa do restartu.

Pomiar na M23: małe rdzenie 1516 → 1804 MHz, duże 299 → 2208 MHz, każdy krok zgodny z tabelą, 41 → 45 °C, `M23_CPU_OK`. Wersja 2 (sprawdzona na M23, po restarcie wstała sama) włącza się 30 s po starcie (zadanie `M23CPU`), duże rdzenie w spoczynku trzyma na 787 MHz, a po awarii w pierwszej minucie blokuje się plikiem `C:\m23cpu\proba.txt`. Usuwanie: `S:\m23\cpu-usun.cmd`.

**GPU w Menedżerze zadań (ustalone w kodzie Windows 22631, jeszcze niezrobione).** Taskmgr bierze listę kart z licznika „GPU Engine”, a ten rejestruje tylko `dxgmms2.sys`, czyli droga dla WDDM 2.0+; nasza karta zgłasza 1.3. Karty programowe są pomijane (DXCore `IsHardware`), ale ten znacznik ma tylko BasicRender. Potrzebny jest sterownik WDDM 2.0: `MultiEngineAware`, opis węzła, `QUERYSEGMENT4`; `GpuMmu` i `IoMmu` są w nim osobnymi, opcjonalnymi znacznikami. Do sprawdzenia: jak `dxgmms2` traktuje `CpuTranslatedAddress` przy `SoftGPUAdapter`.

**WDDM, wersja 6 (2.0), zbudowana i sprawdzona na komputerze (56/56), na telefonie jeszcze NIE działała.** `WDDMVersion = 0x2000`, interfejs 0x5023, doszły `QUERYSEGMENT4` i `PHYSICALADAPTERCAPS`; bez wirtualnej pamięci GPU, adresy nadal przez `Patch`. Dzięki temu Windows ma wybrać `dxgmms2`. `wddm.cmd` odmawia, jeśli GPU już działało od startu, i prosi o restart. Działająca wersja 5 jest w `port/m23wddm-v5`.

**Wersja 6 na telefonie:** Windows przyjął kartę jako 2.0 i GPU włączyło się w całości, ale `D3DKMTRender` zwrócił `C0000001` bez wołania sterownika. W `dxgmms2` 22631 (+0x79e18) pamięć programu musi być wcześniej przypięta przez `D3DKMTMakeResident`. **Wersja 7 (58/58 na komputerze, na telefonie jeszcze NIE):** `trojkat2.exe` tworzy kolejkę pamięci, woła `MakeResident` i sam czeka na GPU; `PHYSICALADAPTERCAPS` przyjmuje też krótszą strukturę (Windows pytał o mniejszą i dostawał odmowę).

**Wersja 7 na telefonie: crash 0x7E** (raport pokazał 0x76, bo reset przekłamał bit): `memmove` jądra czytało spod złego adresu w wątku systemowym. Log urywa się po drugim `QUERYSEGMENT4`, przed `CreateDevice`, GPU nie było jeszcze włączane. Dokładna przyczyna nieznana; jedyna różnica na tym odcinku wobec wersji 6 to przyjęta odpowiedź na `PHYSICALADAPTERCAPS`. **Wersja 8 (57/57 na komputerze, na telefonie jeszcze NIE):** znów odmawia na to pytanie (Windows sam wpisuje jeden silnik), poprawka `MakeResident` zostaje.

Po crashu Windows trzeba raz uruchomić, żeby odtworzył dziennik dysku, inaczej TWRP widzi stare pliki. Log można też znaleźć bezpośrednio na partycji szybkim skanerem (ok. 1 GB/s, tylko odczyt).

**Wersja 8 na telefonie:** bez crasha, `MakeResident` działa, Windows wywołał `Render`, ale nasz sterownik zwrócił `C000000D`: `DxgkCbGetHandleData` nie daje danych sterownikom WDDM 2 (`dxgkrnl` 22631 +0x2d08f4). **Wersja 9 (58/58 na komputerze, na telefonie jeszcze NIE):** używa `DxgkCbAcquireHandleData` i `DxgkCbReleaseHandleData`.

**Wersja 9 na telefonie: działa, Adreno 619 jest w Menedżerze zadań** (Wydajność: użycie, pamięć 1,0/1,8 MB i 0,1/64 MB). `M23_TROJKAT_OK`, 1583 klatki, ok. 12 kl./s, 0 złych pikseli. Samoczynny start po restarcie jeszcze niepotwierdzony dla tej wersji. Kopia: `port/m23wddm-v9`.

**Wersja 10 (na telefonie jeszcze NIE):** pamięć karty to osobny kawałek RAM do 128 MB (`VidAlloc` w `hw.c`; gdy Windows tyle nie ma, 64, 32, 16 albo 8), z 64 tablicami stron pod adresem GPU `0x64000000` (`VID_VA`). Strony nie muszą leżeć obok siebie: `dxgmms2` czyta numery stron z MDL po jednej (22631 +0x36328). Program z trójkątami najpierw zajmuje 3/4 tej pamięci i zapisuje w wyniku `pamiec_karty_MB`, `proba_MB`, `obraz_na_MB`.

**Kolejność dalszych prac (decyzja użytkownika, 30.12.2026):** najpierw własna część Direct3D dla sterownika WDDM, dopiero potem Turnip i DXVK. Pobranie kodu Mesa wymaga osobnej zgody.

**Direct3D na Adreno (30.12.2026: pierwszy obraz na telefonie):** biblioteka `port/m23d3d/pakiet/m23d3d.dll` zawiera część Direct3D 10 i sterownik Adreno (freedreno) z Mesy 26.0.8. Zmiany w Mesie robi `port/m23d3d/patch_mesa.py`, a `m23drm.c` zastępuje jej linuksowy interfejs jądra naszym sterownikiem WDDM 11: jedna pamięć na program (połowa pamięci karty) pod stałym adresem GPU 0x70000000 i listy poleceń. Musi być budowana z `-mno-ms-bitfields`. Domyślnie wyłączone: kafelki GMEM, kompresja UBWC i LRZ.

Kontrola na komputerze: udawane GPU (`m23_fake.c`) czyta wszystkie polecenia i zgłasza zakazane rejestry oraz adresy poza pamięcią (0 błędów w 10 437 pakietach), a obraz po nowym tłumaczeniu shaderów zgadza się z rysowaniem Microsoftu (0 z 65 536 pikseli). Samego rysowania przez GPU to nie sprawdza.

Wynik na M23: sterownik WDDM 11 `M23_WDDM_OK`, trójkąt przez Direct3D narysowany przez Adreno 619 z 0 złych pikseli (50 obrazków 256x256 z odczytem w ok. 805 ms), 51 z 51 prac skończonych. Scena 2 miała 25 018 złych pikseli, bo freedreno nie odświeżał bufora stałych nr 0 po zmianie jego zawartości (`rebind_resource_in_ctx`). Poprawione w `patch_mesa.py`, na telefonie potwierdzone: obie sceny 0 złych pikseli, `M23_D3D_OK` w obu próbach (50 obrazków w 519-791 ms). Kopie: `port/m23wddm-v11` i `port/m23d3d-v1-dziala`.

**Obraz w oknie (działa na M23, 30.12.2026: 306 i 310 klatek, 30,5-31 na sekundę w oknie 800x800, 0 odrzuconych; na klatkę GPU ok. 11 ms, kopia 19 ms, okno 1,8 ms; kopia wersji `port/m23d3d-v2-okno`):** `m23_show` w `d3d10_gdi.c` odczytuje obraz z karty i oddaje go GDI do okna programu; uchwyt okna pochodzi z `pDXGIContext`. Próba: `S:\m23\okno.cmd` (`d3dwin.exe`, obracająca się kostka). `skrot.cmd` tworzy na pulpicie ikonę „CMD M23”.

**Biblioteka Direct3D na stałe (działa na M23, 30.12.2026; kopia `port/m23d3d-v3-stale`): kostka na Adreno 58,1 klatek/s, na klatkę GPU 8,2 ms, kopia 5,6 ms, okno 2,3 ms. Zwykły program dostał mimo ustawienia kartę Microsoftu i procesor narysował tę samą scenę szybciej: 112,4 klatek/s.** `S:\m23\stale.cmd` zostawia `m23d3d.dll` w System32, jeśli kostka na Adreno wyjdzie dobrze; `S:\m23\d3d-usun.cmd` ją usuwa; `C:\m23d3d\adreno.cmd "ścieżka\program.exe"` przydziela programowi Adreno. Kopiowanie obrazu do okna idzie teraz na 4 rdzeniach. Pamięć karty (64 MB na program) jest brana dopiero przy tworzeniu urządzenia; gdy jej brakuje, program dostaje E_OUTOFMEMORY. Pulpit (`dwm.exe`) nadal rysuje procesor, bo ekran obsługuje sterownik Microsoftu.

**Czemu Adreno przegrywa z procesorem:** sterownik uruchamia GPU na stałe w najniższym punkcie (253 MHz, najniższe napięcie, stała pamięć). Tabela Linuksa (`sm6350.dtsi`): 253, 355, 430, 565 MHz dla wszystkich odmian układu, 650-850 MHz tylko dla lepszych. Do tego `run_list` w `gx.c` po 4 ms przechodzi na drzemki po ok. 1 ms lub dłużej. Podniesienie taktowania wymaga zgody użytkownika, napięć z tabeli i pilnowania temperatury.

**Sterownik WDDM 12: szybsze GPU (sprawdzony w symulacji, na telefonie jeszcze nie).** Prędkości 253/355/430/565 MHz z napięciami z tabeli telefonu (`cmd-db`), zmienia je GMU (`dcvs` w `gx.c`, jak `a6xx_gmu_set_freq`), do tego żądanie szybszej pamięci (numery 7/8/9 z tabeli telefonu). Przy starcie każda prędkość jest próbowana, mierzona i sprawdzana 50 zapisami GPU; nieudana jest pomijana. 0,3 s bez pracy: powrót do 253 MHz. Czujniki GPU (tsens0 13 i 14) co 0,2 s: od 75 °C krok w dół, od 85 °C lub bez odczytu 253 MHz, poniżej 68 °C krok w górę. Powrót: pakiet z `port/m23wddm-v11`.

**Biblioteka na stałe psuła pulpit (30.12.2026).** Po `stale.cmd` programy z nowymi oknami (explorer, Menedżer zadań, LogonUI, consent) padały w `Windows.UI.Xaml.dll` (`c000027b`, w środku `80070057`), bo same brały Adreno. Naprawa z TWRP: `tools/d3d_off.sh find`, potem `write` (zmienia 2 bajty w nazwach `OpenAdapter10*` w kopiach `m23d3d.dll`, bez ruszania struktury NTFS). Nowa biblioteka działa tylko w programach z wpisem `GpuPreference=2;` (`adreno.cmd` albo Ustawienia, Ekran, Grafika) i w naszych testach. Nowy `stale.cmd` sprawdza explorera i sam cofa instalację po awarii. **Na telefonie: `M23_STALE_OK`, pulpit działa, program bez przydziału dostaje odmowę.** Kostka: Adreno 58,4 kl./s (GPU 7,8 ms, kopia 5,9 ms, okno 2,2 ms), procesor 113,1 kl./s.

**Czemu szybsze GPU nic nie dało (30.12.2026).** `WaitSeq` w `m23drm.c` zasypiał przez `Sleep (1)`, a to trwa do tyknięcia zegara Windows (15,6 ms), więc klatka nie mogła być krótsza niż ok. 16 ms, czyli górna granica to 64 kl./s. Teraz 4 ms dokładnego czekania, potem precyzyjny zegar co 0,5 ms. Pomiar na komputerze: praca 0,3 ms kosztowała 15,6 ms, teraz 0,3 ms. Poprzednia biblioteka: `port/m23d3d-v4-wybrane`. **Na telefonie: Adreno 111,0 kl./s (było 58,4), procesor 112,6.** Klatka: GPU 2,5 ms, kopia 3,7 ms, okno 1,9 ms. Sterownik 12 w logu: 565 MHz, 37 °C. Kopie działających wersji: `port/m23d3d-v5-szybkie-czekanie`, `port/m23wddm-v12`. Windows nadal sam wybiera Basic Render Driver mimo `GpuPreference=2`.

**Ekran dla pulpitu: ustalenia (30.12.2026, tylko na komputerze).**

- `dwmcore.dll` przyjmuje poziomy Direct3D 9.2-12.1, więc nasze 10.0 wystarcza co do numeru.
- Ekran czyta stały bufor `0xA0000000`. Pierwsza wersja może kopiować do niego gotowy obraz przez GPU i nie ruszać rejestrów wyświetlacza (możliwe rozrywanie obrazu).
- `d3ddesk.exe` rysuje to, co pulpit (D2D, tekst, rozmycie). Na PC z rysowaniem przez procesor: `M23_DESK_OK`. Na Adreno niesprawdzone, uruchamia go `pulpit.cmd`.
- Wspólne obrazy: biblioteka mówi "tak" przy tworzeniu (`MISC_SHARED`), ale `OpenResource` nie działa. To najpewniej psuło explorera. Pamięć każdego programu jest osobna, więc potrzebne są zmiany w sterowniku i bibliotece.
- Kolejność: 1. `pulpit.cmd` na Adreno, 2. wspólne obrazy, 3. część ekranowa sterownika (VidPN), włączana ręcznie.

**Direct3D: wybrana droga (sprawdzona w kodzie, jeszcze nic nie zbudowane).** Mesa 26.0.8 (suma `caf1c006…78bc` zgodna z docs.mesa3d.org, kod w WSL `~/mesa/mesa-26.0.8`):

- `src/gallium/frontends/d3d10umd` to gotowa część Direct3D 10.0 dla Windows (10.1 i 11 wyłączone, `GetCaps` nic nie zgłasza), dziś tylko na programowym rysowaniu.
- `src/gallium/drivers/freedreno` obsługuje Adreno 619 i przyjmuje shadery TGSI, które daje ta część.
- Do napisania: odpowiednik `src/freedreno/drm/msm` (ok. 700 linii bez wspólnego kodu) wołający nasz sterownik przez D3DKMT oraz pokazywanie obrazu (`_Present`, `_Blt`).
- Zmiany w `m23wddm`: `freedreno` wymaga stałych adresów GPU, więc sterownik ma nadawać je każdej pamięci i mapować przed pracą (tablice stron już mamy); polecenia muszą iść prosto z pierścienia, bez dodatkowego poziomu.
- Budowanie: `llvm-mingw` (Windows ARM64), `meson`, `ninja`, `python3-mako`.

**Direct3D 10 zbudowane (30.12.2026), na razie rysuje procesor (`softpipe`).** `port/m23d3d`: budowa `build.sh`, test `d3dtest.cpp`. Na komputerze (x64) `M23_D3D_OK`: trójkąt przez systemowe Direct3D 11 na poziomie 10.0, 0 złych pikseli, 50 obrazków w 71 ms. Wersja ARM64 zbudowana, nieuruchomiona. Jedyna zmiana w Mesie: `int3` w `Debug.cpp`.

`S:\m23\d3d.cmd` (po `wddm.cmd`) na chwilę wgrywa `m23d3d.dll` do System32, rysuje trójkąt przez kartę Adreno i usuwa bibliotekę. Nie zostawiać jej na stałe, dopóki rysuje procesor: programy dostałyby wolniejsze Direct3D niż teraz.

**Dalej:** 1) stałe adresy GPU w `m23wddm` i polecenia prosto z pierścienia; 2) odpowiednik `freedreno/drm/msm` przez D3DKMT; 3) `freedreno` zamiast `softpipe`, trójkąt poza ekranem; 4) pokazywanie w oknie (`_Present`, `_Blt`).

**Wynik na telefonie (30.12.2026, zdjęcie): wersja 10 działa** (`M23_WDDM_OK`, `pamiec_karty_MB=128 proba_MB=96 obraz_na_MB=96`, 0 złych pikseli, 11 kl./s; kopia `port/m23wddm-v10`). **`d3d.cmd`: obie próby `M23_D3D_OK`**, Windows ładuje `m23d3d.dll` dla karty Adreno 619 (poziom 10.0, 50 obrazków w ok. 705 ms, rysuje procesor).

**Pominięte na życzenie użytkownika (30.12.2026):** restart z Windowsa kończy się czarnym, podświetlonym ekranem; obejście to Volume Down + zasilanie. Przyczyna nieznana.

**Etap 7: stały sterownik GPU (`port/m23gpu7`, `S:\m23\gpu7.cmd`; symulacja 28/28).** **Na telefonie działa** (30.12.2026, zdjęcie okna): oba trójkąty rysowane na żywo, 14,3 klatki/s, GPU 254 µs na obrazek, 0 złych pikseli. GPU zajmuje ok. 0,4% czasu klatki; resztę (ok. 70 ms) zużywa procesor, najpewniej głównie na odczyt 1 MB z pamięci bez cache i kontrolę pikseli (niezmierzone osobno). Niesprawdzone na telefonie: wynik końcowy po zamknięciu okna, długa praca, `sc stop`, wyłączanie Windows przy włączonym GPU i reakcja na zawieszenie GPU. `sc start m23gpu7` (ręcznie, raz na start telefonu) włącza GPU jak test 4 (17 kroków) i zostawia je włączone na 253 MHz. Programy z uprawnieniami administratora otwierają `\\.\M23GPU` (jeden naraz): `ReadFile`/`WriteFile` z przesunięciem 0x30000–0x1FFFFF (okno GPU 0x60000000, bufor 2 MB) i `M23_SUBMIT` (opis w `proto.h`). Polecenia programu idą jako `CP_INDIRECT_BUFFER` po `CP_SET_PROTECTED_MODE 1`; lista `a630_protect_regs` z Linuksa blokuje rejestry zasilania, SMMU i kolejki. Zawieszenie GPU (2 s) wyłącza je i odrzuca dalsze polecenia do restartu. Wyłączanie przy `sc stop` i zamykaniu Windows. `trojkat.exe` rysuje dwa obracające się trójkąty 512×512, sprawdza piksele i zapisuje `C:\m23gpu7\trojkat.txt`. To nie jest sterownik ekranu ani Vulkan: zwykłe gry go nie użyją.

**Test 5+6: wypełnianie i pierwszy trójkąt (`port/m23gpu5`, `S:\m23\gpu5.cmd`, 23 kroki; symulacja 29/29).** **Na telefonie: `M23_GPU5_OK`, `WYPELNIANIE: OK`, `TROJKAT: OK`** (30.12.2026): 21632 piksele trójkąta (0x5480, dokładnie pole 208×208/2), 0 złych pikseli, bez błędów SMMU i przerwań, wyłączenie czyste, zegar ok. 274 MHz z pomiaru. Obraz otwarty w Windows w aplikacji Zdjęcia. Obrazek 256×256 RGBA8 w RAM. Krok 18: `CP_BLIT` wypełnia tło i prostokąt; krok 19: trójkąt z własnymi shaderami ir3 (VS: samo `end`, PS: 4×`mov`), bez binningu, prosto do RAM. `gen_state.py` tworzy `draw.h` z `a6xx.xml` jądra i wartości z Mesa Turnip (wpis 615/616/618/619). Wynik: `WYPELNIANIE`/`TROJKAT` OK/NIE oraz `C:\m23gpu5\obraz.bmp`. Błędy: 30/31 wypełnianie (zawieszenie/piksele), 32/33 trójkąt.

**Test 4: wyjście z trybu chronionego (`port/m23gpu4`, `S:\m23\gpu4.cmd`, 21 kroków; symulacja 25/25).** Wersja 1 na telefonie: `M23_GPU4_STOP`, błąd 0x15: SMC działa spod Windows (`scm 1`), ale `PAS_IS_SUPPORTED(13)` zwraca 0 i zatrzymał mój warunek; Linux dla GPU o to nie pyta. **Wersja 2 na telefonie: `M23_GPU4_OK`**: TrustZone przyjął `a615_zap` (`pas_init/pamiec/start 0`), `CP_SET_SECURE_MODE 0` przeszło, GPU zapisało w RAM `4D323352 414D4F4B` i przez cache `4650554B`, bez błędów SMMU, wyłączenie czyste. Wersja 2 tylko zapisuje tę odpowiedź i ładuje plik pod `0x8B716000`, zapasowo `0x8B715400`. Pliki `a615_zap.*` pobiera z `apnhlos` skrypt `tools/get_zap.sh` (tylko odczyt; nie rozpowszechniać), sumy SHA-384 z podpisu się zgadzają. Błędy: 19 plik, 20–24 TrustZone (konwencja, obsługa, INIT, MEM_SETUP, AUTH), 25 tryb, 26 zapis do RAM, 27 zapis przez cache. `a615_zap` (PAS id 13) ładowany przez TrustZone (`PAS INIT_IMAGE`, `MEM_SETUP`, `AUTH_AND_RESET`) pod `0x8B715400` (0x2000, `gpu_region` z `live.dts`; leży w „PIL Reserved” UEFI, więc Windows go nie używa; adres `0xF0D00000` z mainline tu nie pasuje). Potem `CP_SET_SECURE_MODE 0` i pierwszy zapis GPU do RAM (`CP_MEM_WRITE`).

**Test 3: pierwsze polecenia GPU (`port/m23gpu3`).** `S:\m23\gpu3.cmd`, 17 kroków w wersji 3 (14 w wersji 2, 12 w wersji 1): jak test 2, potem procesor poleceń (SQE, `a630_sqe.fw` z `vendor`) wykonuje `CP_ME_INIT` i pakiet, którym GPU samo wpisuje dwa rejestry; mierzy też zegar GPU. Bez zapisu do pamięci i bez TrustZone (`a615_zap` potrzebny dopiero do wyjścia z trybu chronionego). Dodane przywitanie `GPU_SET` przed uśpieniem: jego brak najpewniej tłumaczy `uspienie 0` w teście 2. Testy 2 i 3 dzielą blokadę „raz na uruchomienie Windows”. Kopiuje `tools/push_gpu3.sh`.

**Dopasowanie `qcdxkm7180.sys` do M23, wynik analizy na komputerze (sterownika nie uruchamiano).** (1) Układ wybiera po polu `0x1188`: zna tylko rodziny `0x4F`, `0x57`, `0x67`, `0x71`, przy innej kończy błędem; bezpośredniego źródła tego pola nie ustalono. (2) Ekran: jeden sterownik obsługuje GPU i wyświetlacz DSI, w nazwach ustawień i opcjach INF nie ma trybu bez ekranu. Czyta zmienną UEFI `UEFIDisplayInfo` (120 bajtów, wersja 5), której nasze UEFI nie podaje; jeden z dwóch odczytów znosi jej brak. (3) Wymaga interfejsów innych sterowników Qualcomma: zasilanie (PEP), PIL, SCM/TrEE, SMMU. (4) `qcdxkmsuc7180.mbn` to podpisany plik zabezpieczeń; Samsung prawdopodobnie przyjmie tylko własny (`a615_zap`). (5) W sterowniku jest wbudowane firmware GMU podobne do `a619_gmu.bin`, ale nie identyczne. Wniosek: nie instalować; potrzebne byłyby zamienniki kilku sterowników i pełny opis panelu.

**GPU w Windows, analiza `qcdxkm7180.sys` (z deasemblacji, nic nie uruchomiono).** Jeden sterownik dla rodzin 850/8180/7180/8280. Wariant wybiera funkcja `0x1402aa538` po numerze rodziny procesora w polu `+0x1188` (`0x67` = 7180, Adreno 618, kod `0x50026A`); numer SoC inny niż 425 tylko odnotowuje, inną rodzinę odrzuca. Numeru GPU ze sprzętu w tym miejscu nie czyta. Skąd bierze numer rodziny: nieustalone. Interfejs z `QCOM_PEPDriver` to GUID `ff4f9890-6da8-4beb-a515-fca745286f3d`, rozmiar 0x28, czyli jedna funkcja (argument 0 lub 1). Zasilanie i zegary samego GPU idą przez GMU i menedżera zasilania Windows. Do zrobienia: zasilanie GPU bez PEP, SMMU, zap z telefonu zamiast `qcdxkmsuc7180.mbn`, różnice 618/619 (m.in. inny firmware GMU), wyświetlanie.

**Bateria w Windows działa (UEFI v34, według użytkownika: procent i znak ładowania, ale z opóźnieniem).** v35 sprawdza ładowarkę co sekundę i procent co 10 s (na telefonie jeszcze niesprawdzone). ACPI ma `BAT0` (PNP0C0A) i `AC0` (ACPI0003) dla wbudowanego sterownika Windows. Poziom, napięcie i prąd czyta z SM5714 (0x71 i 0x49), tylko odczyt, ładowarki nie przestawia. 5 V na porcie gaśnie po odłączeniu akcesorium. Sprawdzone w symulacji.

**Dotyk w Windows działa (29.12.2026, według użytkownika; sterownik 1.0.0.2, UEFI v33).** Niesprawdzone: dokładność, kilka palców naraz, działanie po uśpieniu. `port/m23touch/`: `nvt.c` (protokół układu, SPI przełączane nóżkami GPIO 45/46/56/57), `m23touch.c` (sterownik KMDF, ekran dotykowy HID przez VHF), `test.c` (symulator układu), `build.sh`. UEFI v32 dodaje w ACPI urządzenie `M23T0001`. Pakiet `port/m23touch/pakiet/` jest podpisany własnym certyfikatem, więc wymaga trybu testowego Windows. Na telefon trafia przez `tools/push_touch.sh` (TWRP): katalog `m23` na `cache` i UEFI v32 na `boot`. W Windows, w cmd jako administrator: `mountvol S: /S`, potem `S:\m23\install.cmd`; cofnięcie: `usun.cmd`; diagnostyka: `stan.cmd` lub gałąź SYSTEM `Services\m23touch\Parameters`. Sterownik zawiera plik producenta układu, nie publikuj go.

### Pamięć telefonu w Windows (UEFI v27, działa, dyski zablokowane)

v27 opisuje pamięć UFS w ACPI (`QCOM24A5`, tak jak w Galaxy A52), a sterownik `storufs` jest już w Windows PE. **Używaj v27 tylko z `winpe-m23-disk.img`**: ten obraz ma `SanPolicy = 3`, czyli nowe dyski zostają wyłączone i tylko do odczytu, żeby Windows nie ruszył partycji z IMEI. Starsze obrazy Windows PE tej blokady nie mają. Tablice partycji zapisuje `tools/backup_gpt.sh` w `backup/gpt`. Na telefonie (29.12.2026): sterownik i wszystkie 6 dysków `Started`, `SanPolicy` = 3. `diskpart` potwierdził `Offline All` i status `Offline` wszystkich dysków. Powrót: `uefi-m23xq-v26.img`.

### Port USB (UEFI v26, działa)

**Klawiatura USB pisze w Windows PE** (sprawdzone na telefonie 29.12.2026, `uefi-m23xq-v26.img` + `winpe-m23-usb2.img`). Potrzebne były cztery rzeczy: start PHY od zera z sekwencją Samsunga, reset kontrolera przy zacięciu, 5 V włączane dopiero po starcie sterownika i przełącznik linii danych SM5714. Klawiatura ma być podłączona przed startem telefonu.

Wynik v25: **sterownik USB w Windows działa z podłączoną klawiaturą** (PNP0D10 i ROOT_HUB30 `Started`), a 5 V włącza się z ACPI. Pomógł start PHY od zera i reset kontrolera (druga próba). Port nie widział jednak urządzenia (`2A0`), bo linie danych gniazda USB-C nie były połączone z portem. v26 łączy je przełącznikiem SM5714 (I2C 0x25, rejestr 0x06 = 0x89) przed włączeniem 5 V.

Wynik v24: port zacina się tak samo bez prądu dla klawiatury, więc kolejność zasilania nie jest przyczyną. v25 uruchamia w ACPI PHY USB 2.0 od zera, z sekwencją Samsunga dla trybu hosta (`qcom,qusb-phy-host-init-seq`), a przy powtórce resetuje cały kontroler (`GCC_USB30_PRIM_BCR`). W `M23U0001` po wpisie SMMU są: stan PLL, wyłącznik i zegar PHY, liczba prób, stan PLL z każdej próby. Na telefonie jeszcze niesprawdzone.

Decyzja: jeśli v25 nie uruchomi klawiatury, odkładamy USB i sprawdzamy pełny Windows.

Wynik v23: zegar z USB 2.0 nie pomógł, port zacina się także po 3 próbach. Port wystartował w Windows tylko raz (v21), najpewniej gdy klawiatura nie miała prądu. v24: UEFI tylko wykrywa klawiaturę, a 5 V włącza ACPI (`PWR5`) dopiero, gdy sterownik Windows już działa. Pierwsza liczba w `M23L0001` to wynik: 1 = prąd włączony, 2 = zły układ, 3 = zasilanie z zewnątrz, 4 = brak klawiatury, 5 = brak odpowiedzi. Na telefonie jeszcze niesprawdzone.

Wynik v22: 5 V jest włączone, ale port zaciął się przy przełączaniu na hosta (`GSTS=7E800021`, bit 5 = przekroczony czas dostępu do rejestru; `USBSTS=0`). v23 ustawia zegar portu z PHY USB 2.0, tak jak Linux (`qcom,select-utmi-as-pipe-clk`), sprawdza wynik i ponawia do 3 razy. Na telefonie jeszcze niesprawdzone.

Wynik v21: gdy UEFI pominęło swoje kroki USB, `PNP0D10` i `ROOT_HUB30` w Windows **wystartowały** (tryb hosta włącza `HOST` w ACPI), ale port nie miał prądu. Gdy UEFI samo przełączało port na hosta, telefon stawał zaraz potem, także bez ruszania banków SMMU. Dlatego v22 w UEFI tylko włącza 5 V, a resztę robi ACPI. Nowy wpis `M23L0001` pokazuje stan działającego portu. Na telefonie jeszcze niesprawdzone.

Wynik v20: w UEFI jest `5V ON` i `GCTL 102000 -> 101000 (HOST)`, ale telefon staje zaraz potem, na kroku, który ruszał bank kontekstu SMMU portu. **Nie używać v20.** v21 nie dotyka banków kontekstu (ani w UEFI, ani w ACPI): najpierw testuje port, a wpis strumienia przestawia tylko, gdy port nie odpowiada, z osobnym zabezpieczeniem. Na telefonie jeszcze niesprawdzone.

Wynik v19: `GCTL=102000`, czyli w Windows port jest w trybie urządzenia, a nie hosta; reset i zegary działają, a SMMU nadal tłumaczy adresy portu. v20 przełącza port na hosta i wyłącza to tłumaczenie w UEFI oraz w ACPI (`HOST`, wołane z `_PS0` portu). W `M23U0001` ostatnia cyfra GSTS równa 1 oznacza hosta. Na telefonie jeszcze niesprawdzone.

Klawiatura w Windows PE nie dostawała prądu. Trzy przyczyny i poprawki (`port/patch_usb.py`, `port/M23Usb.c`):

- 5 V na porcie włącza układ SM5714 (I2C 0x49, GPIO 27/28), a `ChargerExDxe` Samsunga to atrapa. UEFI włącza teraz 5,0 V (do 0,9 A), ale tylko gdy układ Type-C (0x33) widzi akcesorium i port nie ma zasilania z zewnątrz.
- UEFI startuje port jako urządzenie. Sygnał `18174cf5-6fba-4098-bb6e-36f0d06a044c` przełącza go w tryb hosta.
- `UsbConfigDxe` wyłączał USB przy starcie systemu. Ta procedura jest pominięta, jak w sterownikach Galaxy A52.

Stan: w v16 klawiatura świeci, ale Windows PE jej nie widzi. Podejrzenie: UEFI zostawia portowi (strumień SMMU 0x540) własną mapę pamięci, której Windows nie zna. v17 wyłącza to tłumaczenie tylko dla USB, ale klawiatura nadal nie pisze: `USBXHCI` ładuje się dla `ACPI\PNP0D10` i nie startuje (kod 10, `0xC0000001`). v18 mierzy przyczynę: UEFI testuje kontroler (linijki `M23 USB: test/RESULT`, 12 s na zdjęcie), a w raporcie Windows `ACPI\M23U0001\V-...` pokazuje rejestry w kolejności opisanej w `port/acpi/DSDT.asl`. Wynik v18: Windows odczytał z kontrolera `1100020`, czyli port żyje, a reszta wpisu została ucięta. Z kodu `USBXHCI.SYS`: przy starcie ten błąd oznacza niedokończony reset albo brak zgłoszenia zatrzymania. v19 z `winpe-m23-usb2.img` pokazuje trzy wpisy: `M23E0001` (test w UEFI), `M23U0001` (przed startem sterownika), `M23P0001` (po jego porażce). Jeśli reset kontrolera się nie kończy, obie strony przełączają go na zegar USB 2.0. `winpe-m23-usb.img` (z `tools/make_winpe_usb.sh` i `boot/startnet.cmd`) sam wypisuje raport o USB.

Akcesorium musi być podłączone przed startem telefonu. UEFI z M23 nie ma sterownika xHCI, więc w GRUB-ie klawiatura nie pisze. Test kodu: `port/test_usb.c`. Nie używaj v15: ruszało GPIO 13/14, które chroni TrustZone, i resetowało telefon. Od v16 nieudana próba jest przy następnym starcie pomijana.

Narzędzia do diagnozy:

- `port/bugcheck_trap.S`, `port/patch_trap.py`: przy bugchecku zapisują kod błędu w ramoops i restartują telefon, a UEFI pokazuje raport. Pasuje tylko do jądra 22621 z tego WinPE. Test w qemu: `port/test_trap.py`.
- Wersje v10-v13 śledziły też wywołania funkcji. Ich kod nadpisywał weryfikator sterowników, którego jądro używa, więc sam powodował reset. Nie używać ich do normalnego startu.
- Obraz WinPE ma włączone `testsigning` i ograniczenie do jednego rdzenia (`boot/BCD-winpe-diag`).

## Wi-Fi i bateria (stan)

- Bateria: moduł `port/m23_battery` pokazuje poziom i ładowanie, tylko odczyt.
- Wi-Fi: działa z `wlanmdsp.mbn` z partycji vendor (plik z `apnhlos` ładuje się w kółko). Modem resetuje się co ok. 11 s (`ps_rm`), więc `rmtfs` i `tqftpserv` są wyłączone przy starcie.
- IPA: TrustZone odrzuca firmware (-22), a próby dwa razy zawiesiły telefon. Moduł leży poza katalogiem ładowanym przy starcie. Nie ładuj go bez włączonego watchdoga.
