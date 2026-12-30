// The GPU itself, apart from Windows' graphics rules (wddm.c). hw.c is the real one, test.c has a pretend one.
#pragma once
#define CMD_OFF  0x30000u        // window offsets: 64 KB for the command copy the GPU runs, then unused (the memory Windows hands out is HwVid)
#define CMD_SIZE 0x10000u
#define VID_MAX  0x8000000u      // 128 MB asked for, halved until Windows has it
#define VID_MIN  0x800000u
#define VID_VA   0x64000000u      // same as in gx.h
NTSTATUS HwInit (void);          // may the driver run at all? log, crash marker, firmware, buffer
void HwExit (void);
volatile unsigned *HwWindow (void);            // CPU view of the window (offset 0), uncached: whole aligned words only
volatile unsigned *HwVid (void); void *HwVidMdl (void); unsigned HwVidSize (void);      // the card's memory: CPU view (uncached), MDL with its page numbers, bytes
int  HwStart (BOOLEAN again);    // slow; 1 = on. again: after hibernation, when the hardware has lost its power
int  HwSubmit (unsigned words);  // runs CMD_OFF; 1 done, 0 refused, -1 hung (and switched off)
int  HwSubmitList (unsigned at, unsigned size, const unsigned *pairs, unsigned n);       // the same for commands inside a program's memory
void HwStop (void);
int  HwFast (void);              // running above its lowest speed?
void HwIdle (void);              // nothing to do for a while: back to the lowest speed
int  HwLive (void);
void HwProven (void);            // the start was survived: remove the crash marker
void HwLog (const char *s);
int HwCanLog (void); void HwLogHex (const char *s, unsigned v);
