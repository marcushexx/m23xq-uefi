// Mirrors UEFI debug output into Samsung's sec_log ring buffer, which survives a warm reset.
// TWRP then shows it in /proc/last_kmsg. Address: "sec_log=0x200000@0xB1200000" in the phone's cmdline;
// layout: include/linux/samsung/debug/sec_log_buf.h in Samsung's kernel.
#ifndef SEC_LOG_H_
#define SEC_LOG_H_

#ifndef SEC_LOG_BASE
#define SEC_LOG_BASE  0xB1200000UL
#endif
#define SEC_LOG_SIZE  0x200000U
#define SEC_LOG_MAGIC 0x4D474F4CU

typedef struct {
  volatile UINT32 BootCount;
  volatile UINT32 Magic;
  volatile UINT32 Index;
  volatile UINT32 PreviousIndex;
  volatile UINT8  Data[SEC_LOG_SIZE - 16];
} SEC_LOG_BUFFER;

STATIC
VOID
SecLogWrite (
  IN CONST UINT8 *Buffer,
  IN UINTN        Length)
{
  SEC_LOG_BUFFER *Log = (SEC_LOG_BUFFER *)(UINTN)SEC_LOG_BASE;

  // The bootloader sets the buffer up. Without its magic, leave the memory alone.
  if (Log->Magic != SEC_LOG_MAGIC) {
    return;
  }

  UINT32 Index = Log->Index;

  for (UINTN i = 0; i < Length; i++) {
    Log->Data[Index % sizeof (Log->Data)] = Buffer[i];
    Index++;
  }

  MemoryFence ();
  Log->Index = Index;
  MemoryFence ();
}

#endif
