// Minimal ACPI for the Samsung Galaxy M23 5G (SM7225): processors and the USB host port.
// Internal storage is left out on purpose: an OS that boots with these tables cannot see the phone's partitions.
DefinitionBlock ("DSDT.aml", "DSDT", 2, "SAMSNG", "M23XQ   ", 1)
{
    Scope (\_SB)
    {
        Device (CPU0)
        {
            Name (_HID, "ACPI0007")
            Name (_UID, 0)
            Method (_STA, 0, NotSerialized) { Return (0x0F) }
        }

        Device (CPU1)
        {
            Name (_HID, "ACPI0007")
            Name (_UID, 1)
            Method (_STA, 0, NotSerialized) { Return (0x0F) }
        }

        Device (CPU2)
        {
            Name (_HID, "ACPI0007")
            Name (_UID, 2)
            Method (_STA, 0, NotSerialized) { Return (0x0F) }
        }

        Device (CPU3)
        {
            Name (_HID, "ACPI0007")
            Name (_UID, 3)
            Method (_STA, 0, NotSerialized) { Return (0x0F) }
        }

        Device (CPU4)
        {
            Name (_HID, "ACPI0007")
            Name (_UID, 4)
            Method (_STA, 0, NotSerialized) { Return (0x0F) }
        }

        Device (CPU5)
        {
            Name (_HID, "ACPI0007")
            Name (_UID, 5)
            Method (_STA, 0, NotSerialized) { Return (0x0F) }
        }

        Device (CPU6)
        {
            Name (_HID, "ACPI0007")
            Name (_UID, 6)
            Method (_STA, 0, NotSerialized) { Return (0x0F) }
        }

        Device (CPU7)
        {
            Name (_HID, "ACPI0007")
            Name (_UID, 7)
            Method (_STA, 0, NotSerialized) { Return (0x0F) }
        }

        // M23E, M23U and M23P are not real devices. Their instance IDs carry measurements that "pnputil /enum-devices /problem" shows.
        // Digits come from single-character strings: Windows leaves a terminator inside the result of Mid (ToHexString ()).
        Name (HEXD, Package () { "0", "1", "2", "3", "4", "5", "6", "7", "8", "9", "A", "B", "C", "D", "E", "F" })
        Method (HX, 2, Serialized)
        {
            Local0 = Concatenate (Arg0, "-")
            Local1 = 28
            Local3 = 0
            While (1)
            {
                Local2 = ((Arg1 >> Local1) & 0x0F)
                If ((Local2 != 0) || (Local3 != 0) || (Local1 == 0))
                {
                    Local0 = Concatenate (Local0, DerefOf (HEXD [Local2]))
                    Local3 = 1
                }
                If (Local1 == 0) { Break }
                Local1 -= 4
            }
            Return (Local0)
        }

        Method (RD32, 1, Serialized)
        {
            OperationRegion (ANYR, SystemMemory, Arg0, 4)
            Field (ANYR, DWordAcc, NoLock, Preserve) { ANYV, 32 }
            Return (ANYV)
        }

        Method (WR32, 2, Serialized)
        {
            OperationRegion (ANYR, SystemMemory, Arg0, 4)
            Field (ANYR, DWordAcc, NoLock, Preserve) { ANYV, 32 }
            ANYV = Arg1
        }

        // <HOST> TRUE if the port is in host mode and its xHCI registers answer (running, or halted)
        Method (HOK, 0, Serialized)
        {
            If ((RD32 (0x0A60C110) & 0x3800) != 0x1000) { Return (0) }
            If ((RD32 (0x0A600020) & 1) != 0) { Return (1) }
            Return (RD32 (0x0A600024) & 1)
        }

        // Start the USB 2.0 PHY from scratch: reset, then Samsung's settings for host mode (qcom,qusb-phy-host-init-seq in live.dts),
        // keeping the factory trim in the high half of TUNE1. Bit 0 of the result: PLL locked.
        Method (PHYI, 0, Serialized)
        {
            Local1 = (RD32 (0x088E3240) & 0xF0)
            If (Local1 == 0) { Local1 = 0x40 }
            WR32 (0x0011D000, RD32 (0x0011D000) | 1)
            Sleep (1)
            WR32 (0x0011D000, RD32 (0x0011D000) & 0xFFFFFFFE)
            Sleep (1)
            WR32 (0x088E3210, 0x23)
            WR32 (0x088E3004, 0x03)
            WR32 (0x088E318C, 0x7C)
            WR32 (0x088E302C, 0x80)
            WR32 (0x088E3184, 0x0A)
            WR32 (0x088E30B4, 0x19)
            WR32 (0x088E3194, 0x40)
            WR32 (0x088E3198, 0x15)
            WR32 (0x088E3214, 0x21)
            WR32 (0x088E3220, 0x08)
            WR32 (0x088E3224, 0x58)
            WR32 (0x088E3240, Local1 | 0x06)
            WR32 (0x088E3244, 0x2B)
            WR32 (0x088E3248, 0xCA)
            WR32 (0x088E324C, 0x00)
            WR32 (0x088E3250, 0x03)
            WR32 (0x088E323C, 0x30)
            WR32 (0x088E3210, 0x22)
            Local0 = 0
            While (Local0 < 20)
            {
                Sleep (1)
                If ((RD32 (0x088E31A0) & 1) != 0) { Break }
                Local0++
            }
            Return (RD32 (0x088E31A0) & 0xFF)
        }

        Name (NHST, 0)
        Name (PHYR, 0)
        Name (SGCT, 0)
        Name (SPH2, 0)
        Name (SPH3, 0)
        Name (SBUS, 0)
        Name (SUCT, 0)
        Name (SUC1, 0)
        Name (SFLA, 0)
        // Host mode for the USB port, up to 3 tries. Order as in Linux (dwc3-qcom.c, phy-qcom-qusb2.c, core.c).
        Method (HOST, 0, Serialized)
        {
            Local1 = 0
            While (Local1 < 3)
            {
                If (HOK () != 0) { Break }
                Local1++
                NHST++
                WR32 (0x0011A018, RD32 (0x0011A018) | 1)
                WR32 (0x0011A014, RD32 (0x0011A014) | 1)
                If (Local1 == 1)
                {
                    WR32 (0x0A60C704, RD32 (0x0A60C704) & 0x7FFFFFFF)
                    Local0 = 0
                    While (Local0 < 20)
                    {
                        If ((RD32 (0x0A60C70C) & 0x00400000) != 0) { Break }
                        Sleep (1)
                        Local0++
                    }
                    SGCT = (RD32 (0x0A60C110) & 0xFFFFC7FF)
                    SPH2 = (RD32 (0x0A60C200) & 0x7FFFFEBF)
                    SPH3 = (RD32 (0x0A60C2C0) & 0x7FFDFFFF)
                    SBUS = RD32 (0x0A60C100)
                    SUC1 = RD32 (0x0A60C11C)
                    SUCT = RD32 (0x0A60C12C)
                    SFLA = RD32 (0x0A60C630)
                }
                Else
                {
                    // Still stuck: reset the whole controller and put UEFI's settings back
                    WR32 (0x0011A000, RD32 (0x0011A000) | 1)
                    Sleep (2)
                    WR32 (0x0011A000, RD32 (0x0011A000) & 0xFFFFFFFE)
                    Sleep (10)
                }
                WR32 (0x0A60C110, SGCT | 0x0800)
                WR32 (0x0A60C200, SPH2 | 0x80000000)
                WR32 (0x0A60C2C0, SPH3)
                Sleep (10)
                WR32 (0x0A6F8810, RD32 (0x0A6F8810) & 0xEFEFFFFF)
                WR32 (0x0A6F8830, RD32 (0x0A6F8830) & 0xFEFFFFFF)
                PHYR = ((PHYR << 8) | PHYI ())
                // Clock from the USB 2.0 PHY, there is no USB 3 link on this phone (Linux: qcom,select-utmi-as-pipe-clk)
                WR32 (0x0A6F8808, RD32 (0x0A6F8808) | 0x0100)
                Sleep (1)
                WR32 (0x0A6F8808, RD32 (0x0A6F8808) | 0x0009)
                Sleep (1)
                WR32 (0x0A6F8808, RD32 (0x0A6F8808) & 0xFFFFFEFF)
                Sleep (1)
                WR32 (0x0A60C200, SPH2)
                Sleep (100)
                WR32 (0x0A60C110, SGCT)
                If (Local1 > 1)
                {
                    WR32 (0x0A60C100, SBUS)
                    WR32 (0x0A60C11C, SUC1)
                    WR32 (0x0A60C12C, SUCT)
                    WR32 (0x0A60C630, SFLA)
                }
                WR32 (0x0A60C110, SGCT | 0x1000)
                Sleep (50)
            }
        }
        // </HOST>

        // What UEFI measured, see Note () in M23Usb.c
        Device (M23E)
        {
            Name (_HID, "M23E0001")
            Method (_UID, 0, Serialized)
            {
                Local6 = "E"
                Local7 = 1
                If (RD32 (0xB1B95000) != 0x4D323355) { Return ("E-NONE") }
                While (Local7 < 16)
                {
                    Local6 = HX (Local6, RD32 (0xB1B95000 + (Local7 * 4)))
                    Local7++
                }
                Return (Local6)
            }
        }

        // The USB controller once Windows runs, before its driver starts:
        // capability - GCTL - USBCMD - USBSTS - glue config - SMMU s2cr - PHY PLL status -
        // PHY power down - its clock - then after HOST (): tries - PLL status per try (bit 0 = locked) - GCTL - GSTS (last digit 1 = host,
        // bit 5 = register timeout) - USBSTS - after a reset: done? - USBSTS (1 = halted, good) - port 1
        Device (M23U)
        {
            Name (_HID, "M23U0001")
            OperationRegion (XHCI, SystemMemory, 0x0A600000, 0x1000)
            Field (XHCI, DWordAcc, NoLock, Preserve) { CAPL, 32, Offset (0x20), UCMD, 32, USTS, 32, Offset (0x420), PRT1, 32 }
            OperationRegion (DWCG, SystemMemory, 0x0A60C000, 0x1000)
            Field (DWCG, DWordAcc, NoLock, Preserve) { Offset (0x110), GCTL, 32 }
            OperationRegion (QSCR, SystemMemory, 0x0A6F8000, 0x1000)
            Field (QSCR, DWordAcc, NoLock, Preserve) { Offset (0x808), QCFG, 32 }
            OperationRegion (GCCU, SystemMemory, 0x0011A000, 0x1000)
            Field (GCCU, DWordAcc, NoLock, Preserve) { Offset (0x004), GDSC, 32, Offset (0x00C), MCLK, 32, Offset (0x058), PCLK, 32 }
            Name (BUF, 0)

            Method (S2CR, 0, Serialized)
            {
                Local0 = 0
                While (Local0 < 0x80)
                {
                    If ((RD32 (0x15000800 + (Local0 * 4)) & 0x80007FFF) == 0x80000540)
                    {
                        Return (RD32 (0x15000C00 + (Local0 * 4)))
                    }
                    Local0++
                }
                Return (0xFFFF)
            }

            Method (RST, 0, Serialized)
            {
                UCMD = 2
                Local0 = 0
                While (Local0 < 50)
                {
                    If (((UCMD & 2) == 0) && ((USTS & 0x800) == 0)) { Return (1) }
                    Sleep (2)
                    Local0++
                }
                Return (0)
            }

            Method (_UID, 0, Serialized)
            {
                If (ObjectType (BUF) == 2) { Return (BUF) }
                Local1 = HX (HX (HX (HX ("V", CAPL), GCTL), UCMD), USTS)
                Local1 = HX (HX (Local1, QCFG), S2CR ())
                Local1 = HX (HX (HX (Local1, RD32 (0x088E31A0)), RD32 (0x088E3210)), RD32 (0x0011A018))
                HOST ()
                Local1 = HX (HX (HX (HX (HX (Local1, NHST), PHYR), GCTL), RD32 (0x0A60C118)), USTS)
                If ((UCMD & 1) == 0)
                {
                    Local2 = RST ()
                    Local1 = HX (HX (HX (Local1, Local2), USTS), PRT1)
                }
                CopyObject (Local1, BUF)
                Return (Local1)
            }
        }

        // The controller at the moment its driver gave up: (power-ups << 8 | power-downs) - USBCMD - USBSTS - CONFIG - (forced to host, times << 16 | GCTL low half) - ERSTSZ -
        // ERDP - IMAN - port 1 - GSTS - GUSB2PHYCFG - GUSB3PIPECTL - SMMU fault - legacy ownership
        Name (SNAP, Package (14) { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 })
        Name (NUP, 0)
        Name (NDN, 0)
        Device (M23P)
        {
            Name (_HID, "M23P0001")
            Method (_STA, 0, NotSerialized)
            {
                If (NDN == 0) { Return (0) }
                Return (0x0F)
            }
            Method (_UID, 0, Serialized)
            {
                Local6 = "P"
                Local7 = 0
                While (Local7 < 14)
                {
                    Local6 = HX (Local6, DerefOf (SNAP [Local7]))
                    Local7++
                }
                Return (Local6)
            }
        }

        // <I2C> 5 V for an accessory: charger SM5714 (0x49) and its Type-C part (0x33) on GPIO 27 (SDA) / 28 (SCL), as in M23Usb.c
        Mutex (I2CM, 0)
        Name (OSDA, 0)
        Name (OSCL, 0)
        Name (PWOK, 0)
        Method (SDAL, 1, Serialized)
        {
            If (Arg0 != 0) { WR32 (0x0F11B000, (OSDA & 0xFFFFFC00) | 0x003) }
            Else { WR32 (0x0F11B000, (OSDA & 0xFFFFFC00) | 0x203) }
            Stall (5)
            Return (0)
        }
        Method (SCLL, 0, Serialized)
        {
            WR32 (0x0F11C000, (OSCL & 0xFFFFFC00) | 0x203)
            Stall (5)
            Return (0)
        }
        Method (SCLH, 0, Serialized)
        {
            WR32 (0x0F11C000, (OSCL & 0xFFFFFC00) | 0x003)
            Stall (5)
            Local0 = 0
            While (Local0 < 200)
            {
                If ((RD32 (0x0F11C004) & 1) != 0) { Return (1) }
                Stall (5)
                Local0++
            }
            Return (0)
        }
        Method (I2ST, 0, Serialized)
        {
            SDAL (1)
            SCLH ()
            SDAL (0)
            SCLL ()
            Return (0)
        }
        Method (I2SP, 0, Serialized)
        {
            SDAL (0)
            SCLH ()
            SDAL (1)
            Return (0)
        }
        // 1 = acknowledged
        Method (SEND, 1, Serialized)
        {
            Local0 = 0x80
            While (Local0 != 0)
            {
                SDAL (Arg0 & Local0)
                SCLH ()
                SCLL ()
                Local0 = (Local0 >> 1)
            }
            SDAL (1)
            SCLH ()
            Local1 = (RD32 (0x0F11B004) & 1)
            SCLL ()
            If (Local1 != 0) { Return (0) }
            Return (1)
        }
        // Register value, 0x100 = no answer
        Method (RREG, 2, Serialized)
        {
            Local1 = 0x100
            I2ST ()
            Local2 = SEND (Arg0 << 1)
            If (Local2 != 0) { Local2 = SEND (Arg1) }
            If (Local2 != 0)
            {
                I2ST ()
                Local2 = SEND ((Arg0 << 1) | 1)
            }
            If (Local2 != 0)
            {
                Local1 = 0
                SDAL (1)
                Local0 = 0
                While (Local0 < 8)
                {
                    SCLH ()
                    Local1 = ((Local1 << 1) | (RD32 (0x0F11B004) & 1))
                    SCLL ()
                    Local0++
                }
                SDAL (1)
                SCLH ()
                SCLL ()
            }
            I2SP ()
            Return (Local1)
        }
        Method (WREG, 3, Serialized)
        {
            I2ST ()
            Local2 = SEND (Arg0 << 1)
            If (Local2 != 0) { Local2 = SEND (Arg1) }
            If (Local2 != 0) { Local2 = SEND (Arg2) }
            I2SP ()
            Return (Local2)
        }
        // 16-bit registers of the battery gauge (0x71), low byte first; 0x10000 = no answer
        Method (RWRD, 1, Serialized)
        {
            I2ST ()
            Local2 = SEND (0xE2)
            If (Local2 != 0) { Local2 = SEND (Arg0) }
            If (Local2 != 0)
            {
                I2ST ()
                Local2 = SEND (0xE3)
            }
            Local1 = 0x10000
            If (Local2 != 0)
            {
                Local1 = 0
                Local3 = 0
                While (Local3 < 2)
                {
                    SDAL (1)
                    Local4 = 0
                    Local0 = 0
                    While (Local0 < 8)
                    {
                        SCLH ()
                        Local4 = ((Local4 << 1) | (RD32 (0x0F11B004) & 1))
                        SCLL ()
                        Local0++
                    }
                    Local1 = (Local1 | (Local4 << (Local3 * 8)))
                    SDAL (Local3)
                    SCLH ()
                    SCLL ()
                    Local3++
                }
            }
            I2SP ()
            Return (Local1)
        }
        Method (SRAM, 1, Serialized)
        {
            I2ST ()
            Local2 = SEND (0xE2)
            If (Local2 != 0) { Local2 = SEND (0x8C) }
            If (Local2 != 0) { Local2 = SEND (Arg0) }
            If (Local2 != 0) { Local2 = SEND (0) }
            I2SP ()
            If (Local2 == 0) { Return (0x10000) }
            Return (RWRD (0x8D))
        }
        // Battery, read only, registers as in port/m23_battery. A failed read keeps the last values: a false 0 % would make Windows switch off.
        Name (BSOC, 0xFFFF)
        Name (BVLT, 0)
        Name (BCUR, 0)
        Name (BNEG, 0)
        Name (CST1, 0)
        Name (CST2, 0)
        Name (CREG, 0)
        Method (BATS, 0, Serialized)
        {
            Acquire (I2CM, 0xFFFF)
            OSDA = RD32 (0x0F11B000)
            OSCL = RD32 (0x0F11C000)
            WR32 (0x0F11B004, 0)
            WR32 (0x0F11C004, 0)
            I2SP ()
            Local0 = RREG (0x49, 0x0D)
            Local1 = RREG (0x49, 0x0E)
            If (((Local0 | Local1) & 0x100) == 0)
            {
                CST1 = Local0
                CST2 = Local1
            }
            WR32 (0x0F11C000, OSCL)
            WR32 (0x0F11B000, OSDA)
            Release (I2CM)
            Return (CST1)
        }
        Method (BATR, 0, Serialized)
        {
            BATS ()
            Acquire (I2CM, 0xFFFF)
            OSDA = RD32 (0x0F11B000)
            OSCL = RD32 (0x0F11C000)
            WR32 (0x0F11B004, 0)
            WR32 (0x0F11C004, 0)
            I2SP ()
            CREG = ((RREG (0x49, 0x13) << 24) | ((RREG (0x49, 0x14) & 0xFF) << 16) | ((RREG (0x49, 0x15) & 0xFF) << 8) | (RREG (0x49, 0x18) & 0xFF))
            Local0 = SRAM (0x03)
            If (Local0 < 0x8000) { BVLT = (2700 + ((Local0 * 10) / 109)) }
            Local1 = SRAM (0x05)
            Local2 = RWRD (0x22)
            If ((Local1 < 0x10000) && (Local2 < 0x10000))
            {
                BNEG = (Local1 >> 15)
                BCUR = (((Local1 & 0x7FFF) * 1000) / 2044)
                If ((Local2 & 0x400) != 0) { BCUR = ((BCUR * 25) / 10) }
            }
            Local3 = SRAM (0x00)
            // an empty battery cannot have this voltage: the gauge is not set up
            If ((Local3 < 0x8000) && ((Local3 >= 0x600) || (BVLT < 3700)))
            {
                BSOC = Local3
                If (BSOC > 0x6400) { BSOC = 0x6400 }
            }
            WR32 (0x0F11C000, OSCL)
            WR32 (0x0F11B000, OSDA)
            Release (I2CM)
            Return (BSOC)
        }
        Name (MOLD, 0)
        Name (MNEW, 0)
        // Connect the data lines of the USB-C socket to the USB port: switch part of the SM5714 (0x25), as set_com_sw (MANSW_OTG)
        // and set_manual_sw (1) in sm5714-muic.c; charger detection on the same lines off (set_bc12 (0)). Without it the port never sees the device. Not kept without power.
        Method (DPDM, 0, Serialized)
        {
            Local0 = RREG (0x25, 0x06)
            Local1 = RREG (0x25, 0x05)
            MOLD = ((Local1 << 16) | Local0)
            If (((Local0 | Local1) & 0x100) != 0) { Return (0) }
            WREG (0x25, 0x05, Local1 | 0x22)
            WREG (0x25, 0x06, (Local0 & 0xC0) | 0x09)
            WREG (0x25, 0x06, (Local0 & 0x40) | 0x89)
            MNEW = ((RREG (0x25, 0x05) << 16) | RREG (0x25, 0x06))
            Return (1)
        }
        Name (BSAV, 0)
        Name (OR23, 0)
        Name (OR14, 0)
        // 5 V off: the charger back as it was
        Method (PWOF, 0, Serialized)
        {
            If (BSAV == 0) { Return (0) }
            Acquire (I2CM, 0xFFFF)
            OSDA = RD32 (0x0F11B000)
            OSCL = RD32 (0x0F11C000)
            WR32 (0x0F11B004, 0)
            WR32 (0x0F11C004, 0)
            I2SP ()
            If (RREG (0x49, 0x4E) == 0x57)
            {
                WREG (0x49, 0x14, (OR14 & 0xF0) | 0x05)
                WREG (0x49, 0x23, OR23 & 0xFF)
            }
            BSAV = 0
            WR32 (0x0F11C000, OSCL)
            WR32 (0x0F11B000, OSDA)
            Release (I2CM)
            Return (1)
        }
        // Type-C state, read only: 2 = accessory, 0x100 = no answer
        Method (TCST, 0, Serialized)
        {
            Acquire (I2CM, 0xFFFF)
            OSDA = RD32 (0x0F11B000)
            OSCL = RD32 (0x0F11C000)
            WR32 (0x0F11B004, 0)
            WR32 (0x0F11C004, 0)
            I2SP ()
            Local4 = RREG (0x33, 0x28)
            WR32 (0x0F11C000, OSCL)
            WR32 (0x0F11B000, OSDA)
            Release (I2CM)
            Return (Local4)
        }
        // Nothing on the socket: look for chargers and accessories again (UEFI does this only once, at its start). Returns the Type-C state.
        Method (ROLE, 0, Serialized)
        {
            Acquire (I2CM, 0xFFFF)
            OSDA = RD32 (0x0F11B000)
            OSCL = RD32 (0x0F11C000)
            WR32 (0x0F11B004, 0)
            WR32 (0x0F11C004, 0)
            I2SP ()
            Local4 = RREG (0x33, 0x28)
            If ((Local4 & 0x107) == 0)
            {
                WREG (0x33, 0x29, 0x41)
                WREG (0x33, 0x2B, 0x80)
            }
            WR32 (0x0F11C000, OSCL)
            WR32 (0x0F11B000, OSDA)
            Release (I2CM)
            Return (Local4)
        }
        // 1 = 5 V on; 2 wrong chip, 3 powered from outside, 4 no accessory, 5 no answer. 5.0 V, at most 0.9 A.
        Method (PWR5, 0, Serialized)
        {
            Acquire (I2CM, 0xFFFF)
            OSDA = RD32 (0x0F11B000)
            OSCL = RD32 (0x0F11C000)
            WR32 (0x0F11B004, 0)
            WR32 (0x0F11C004, 0)
            I2SP ()
            Local4 = 5
            Local0 = RREG (0x49, 0x4E)
            Local1 = RREG (0x49, 0x0D)
            Local2 = RREG (0x33, 0x28)
            If (Local0 != 0x57) { Local4 = 2 }
            Else
            {
                If ((Local1 & 0x101) != 0) { Local4 = 3 }
                Else
                {
                    If ((Local2 & 0x107) != 2) { Local4 = 4 }
                    Else
                    {
                        DPDM ()
                        Local0 = RREG (0x49, 0x23)
                        Local1 = RREG (0x49, 0x14)
                        If (((Local0 | Local1) & 0x100) == 0)
                        {
                            If (BSAV == 0)
                            {
                                OR23 = Local0
                                OR14 = Local1
                                BSAV = 1
                            }
                            Local2 = WREG (0x49, 0x23, (Local0 & 0x30) | 0x45)
                            If (Local2 != 0) { Local2 = WREG (0x49, 0x14, (Local1 & 0xF0) | 0x07) }
                            If (Local2 != 0) { Local4 = 1 }
                        }
                    }
                }
            }
            WR32 (0x0F11C000, OSCL)
            WR32 (0x0F11B000, OSDA)
            Release (I2CM)
            Return (Local4)
        }
        // </I2C>

        // The port while its driver runs; appears with "pnputil /scan-devices", so a few seconds after the start.
        // Turns 5 V on first (result of PWR5): the port only survives the switch to host mode without a powered device. Then: USBCMD - USBSTS -
        // CONFIG - CRCR - ERSTSZ - ERDP - IMAN - port 1 - port 2 - GSTS - SMMU fault - its stream ID - glue config
        Method (PWON, 0, Serialized)
        {
            If ((NUP == 0) || (PWOK == 1) || (PWTR >= 20)) { Return (0) }
            If ((RD32 (0x0A600020) & 1) == 0) { Return (0) }
            // The Type-C part needs a moment to notice the accessory, so ask it a few times
            Local0 = 0
            While (Local0 < 5)
            {
                PWTR++
                PWOK = PWR5 ()
                If (PWOK == 1) { Return (1) }
                If ((PWOK == 4) && (Local0 == 0)) { TYPC = ROLE () }
                Sleep (200)
                Local0++
            }
            // still nothing: do not wait for Windows' own next poll
            Notify (TZ00, 0x80)
            Return (PWOK)
        }
        Name (PWTR, 0)

        // Watches the port for as long as Windows runs: it polls thermal zone TZ00 (a constant) every second, every third poll comes here.
        // No power yet: try again. Powered, but nothing on the port for 12 s: power off, then on again if an accessory is there.
        Name (TICK, 0)
        Name (IDLE, 0)
        Name (CYCL, 0)
        Name (TYPC, 0)
        Name (URAN, 0)
        Method (WTCH, 0, Serialized)
        {
            TICK++
            If (NUP != 0)
            {
                Local0 = (RD32 (0x0A600020) & 1)
                If (Local0 != 0) { URAN = 1 }
                If (PWOK == 1)
                {
                    // A device on the running port is never cut off, whatever the Type-C part says (v35 trusted a single reading).
                    // Otherwise off after 2 polls in a row without an accessory, or 4 with one that stays silent.
                    TYPC = TCST ()
                    If ((Local0 != 0) && (((RD32 (0x0A600420) | RD32 (0x0A600430)) & 1) != 0)) { IDLE = 0 }
                    ElseIf ((TYPC < 0x100) && ((TYPC & 7) != 2)) { IDLE += 2 }
                    ElseIf (Local0 != 0) { IDLE++ }
                    Else { IDLE = 0 }
                    If (IDLE >= 4) { IDLE = 0 CYCL++ PWOF () PWOK = 0 }
                }
                ElseIf (URAN != 0)
                {
                    // also when the controller sleeps again
                    PWTR = 0
                    PWOK = PWR5 ()
                    If ((PWOK == 4) && ((TICK & 1) == 0)) { TYPC = ROLE () }
                }
            }
            If ((TICK == 5) || (TICK == 20)) { Notify (\_SB, 0) }
        }
        // Tells Windows about battery changes, called every second: charger plugged or unplugged at once and again for the
        // next 10 s (the current settles slowly), a new percentage within 10 s.
        Name (BTIC, 0)
        Name (SOON, 0)
        Name (ACLS, 0)
        Name (CSLS, 0)
        Name (SOLS, 0)
        Method (BATN, 0, Serialized)
        {
            BTIC++
            BATS ()
            Local0 = ACON ()
            Local1 = (CST2 & 0x28)
            If ((Local0 != ACLS) || (Local1 != CSLS))
            {
                If (Local0 != ACLS) { Notify (AC0, 0x80) }
                ACLS = Local0
                CSLS = Local1
                SOON = 10
                Notify (BAT0, 0x80)
            }
            ElseIf (SOON != 0)
            {
                SOON--
                Notify (BAT0, 0x80)
            }
            ElseIf ((BTIC % 10) == 0)
            {
                Local2 = (BATR () >> 8)
                If ((Local2 != SOLS) || ((BTIC % 30) == 0)) { SOLS = Local2 Notify (BAT0, 0x80) }
            }
        }
        // One second of work: the battery, and the port every third time
        Method (STEP, 0, Serialized)
        {
            If ((BTIC % 3) == 0) { WTCH () }
            BATN ()
        }
        // Power from outside; the charger's status bit is also set by our own 5 V
        Method (ACON, 0, NotSerialized)
        {
            If ((PWOK != 1) && ((CST1 & 1) != 0)) { Return (1) }
            Return (0)
        }
        Device (AC0)
        {
            Name (_HID, "ACPI0003")
            Name (_PCL, Package () { \_SB })
            Method (_STA, 0, NotSerialized) { Return (0x0F) }
            Method (_PSR, 0, Serialized) { BATS () Return (ACON ()) }
        }
        // 5000 mAh at 3.85 V, in mW
        Device (BAT0)
        {
            Name (_HID, EisaId ("PNP0C0A"))
            Name (_UID, 1)
            Name (_PCL, Package () { \_SB })
            Method (_STA, 0, NotSerialized) { Return (0x1F) }
            Name (_BIF, Package ()
            {
                0, 19250, 19250, 1, 3850, 963, 385, 100, 100, "M23", "", "LION", "Samsung"
            })
            Name (BSTP, Package () { 0, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF })
            Method (_BST, 0, Serialized)
            {
                BATR ()
                Local0 = 0
                If (ACON () == 0) { Local0 = 1 }
                ElseIf ((CST2 & 0x28) == 0x08)
                {
                    // plugged in, but Windows uses more than the charger gives
                    If (BNEG != 0) { Local0 = 1 } Else { Local0 = 2 }
                }
                BSTP [0] = Local0
                BSTP [1] = 0xFFFFFFFF
                BSTP [2] = 0xFFFFFFFF
                BSTP [3] = 0xFFFFFFFF
                If (BVLT != 0)
                {
                    BSTP [1] = ((BCUR * BVLT) / 1000)
                    BSTP [3] = BVLT
                }
                If (BSOC != 0xFFFF) { BSTP [2] = ((BSOC * 19250) / 25600) }
                Return (BSTP)
            }
        }
        ThermalZone (TZ00)
        {
            Name (_TZP, 10)
            Name (_CRT, 3932)
            // Windows polls far less often than _TZP asks (v35: 15 polls in 148 s), so each poll keeps the pace itself for 8 s and
            // then asks for the next one. Before the USB driver starts: one step only, not to hold up the start of Windows.
            Method (_TMP, 0, Serialized)
            {
                STEP ()
                If (NUP != 0)
                {
                    Local0 = 7
                    While (Local0 != 0)
                    {
                        Sleep (1000)
                        STEP ()
                        Local0--
                    }
                    Sleep (1000)
                    Notify (TZ00, 0x80)
                }
                Return (3002)
            }
        }
        // For the logs: polls - power result - power cycles - port 1 - port 2 - Type-C state;
        // before them the battery: level (/256 %) - mV - mA (1xxxx = discharging) - charger status 2, 1 - its registers 13, 14, 15, 18
        Device (M23D)
        {
            Name (_HID, "M23D0001")
            Method (_STA, 0, NotSerialized)
            {
                If (TICK < 5) { Return (0) }
                Return (0x0F)
            }
            Method (_UID, 0, Serialized)
            {
                BATR ()
                Local0 = HX (HX (HX (HX (HX ("B", BSOC), BVLT), (BNEG << 16) | BCUR), (CST2 << 8) | CST1), CREG)
                Return (HX (HX (HX (HX (HX (HX (Concatenate (Local0, "-D"), TICK), PWOK), CYCL), RD32 (0x0A600420)), RD32 (0x0A600430)), TYPC))
            }
        }
        Name (NUPC, 0)
        Device (M23L)
        {
            Name (_HID, "M23L0001")
            Method (_STA, 0, Serialized)
            {
                If (NUP == 0) { Return (0) }
                If ((RD32 (0x0A600020) & 1) == 0) { Return (0) }
                If (PWOK != 1)
                {
                    If (PWON () == 1) { Sleep (1500) }
                }
                Return (0x0F)
            }
            Method (_UID, 0, Serialized)
            {
                Local6 = HX (HX (HX (HX (HX ("L", PWOK), RD32 (0x0A600020)), RD32 (0x0A600024)), RD32 (0x0A600058)), RD32 (0x0A600038))
                Local6 = HX (HX (HX (Local6, RD32 (0x0A600468)), RD32 (0x0A600478)), RD32 (0x0A600460))
                Local6 = HX (HX (HX (Local6, RD32 (0x0A600420)), RD32 (0x0A600430)), RD32 (0x0A60C118))
                Local6 = HX (HX (HX (Local6, MOLD), MNEW), RD32 (0x088E31A0))
                Return (Local6)
            }
        }

        // Touchscreen: the four GPIO pages of the panel's SPI bus, in the order port/m23touch expects (MISO, MOSI, CLK, CS)
        Device (M23T)
        {
            Name (_HID, "M23T0001")
            Name (_UID, Zero)
            Method (_STA) { Return (0x0F) }
            Name (_CRS, ResourceTemplate ()
            {
                Memory32Fixed (ReadWrite, 0x0F12D000, 0x00001000)
                Memory32Fixed (ReadWrite, 0x0F12E000, 0x00001000)
                Memory32Fixed (ReadWrite, 0x0F138000, 0x00001000)
                Memory32Fixed (ReadWrite, 0x0F139000, 0x00001000)
            })
        }

        // DWC3; HOST () switches it to host mode, UEFI leaves it in device mode. GIC SPI 133.
        // Internal storage, as on the Galaxy A52 (a52q); registers and interrupt checked against ufshc@1d84000 in live.dts.
        // Windows must not write here by accident: boot Windows PE only with SanPolicy = 3 (tools/make_winpe_disk.sh).
        Device (UFS0)
        {
            Name (_HID, "QCOM24A5")
            Name (_UID, 0)
            Name (_CCA, 0)
            Name (_CRS, ResourceTemplate ()
            {
                Memory32Fixed (ReadWrite, 0x01D84000, 0x00014000)
                Interrupt (ResourceConsumer, Level, ActiveHigh, Exclusive) { 297 }
            })
            Device (DEV0)
            {
                Name (_ADR, 8)
                Name (_RMV, 0)
            }
        }

        Device (USB0)
        {
            Name (_HID, "PNP0D10")
            Name (_UID, 0)
            Name (_CCA, 0)
            Method (_PS0, 0, Serialized)
            {
                NUP++
                HOST ()
            }
            Method (_PS3, 0, Serialized)
            {
                If ((NUP != 0) && (NDN == 0))
                {
                    NDN++
                    SNAP [0] = ((NUP << 8) | NDN)
                    SNAP [1] = RD32 (0x0A600020)
                    SNAP [2] = RD32 (0x0A600024)
                    SNAP [3] = RD32 (0x0A600058)
                    SNAP [4] = ((NHST << 16) | (RD32 (0x0A60C110) & 0xFFFF))
                    SNAP [5] = RD32 (0x0A600468)
                    SNAP [6] = RD32 (0x0A600478)
                    SNAP [7] = RD32 (0x0A600460)
                    SNAP [8] = RD32 (0x0A600420)
                    SNAP [9] = RD32 (0x0A60C118)
                    SNAP [10] = RD32 (0x0A60C200)
                    SNAP [11] = RD32 (0x0A60C2C0)
                    SNAP [12] = RD32 (0x15000048)
                    SNAP [13] = RD32 (0x0A600000 + ((RD32 (0x0A600010) >> 16) * 4))
                    Notify (\_SB, 0)
                }
            }
            Method (_STA, 0, NotSerialized) { Return (0x0F) }
            Name (_CRS, ResourceTemplate ()
            {
                Memory32Fixed (ReadWrite, 0x0A600000, 0x0000C000)
                Interrupt (ResourceConsumer, Level, ActiveHigh, Exclusive) { 165 }
            })

            Device (RHUB)
            {
                Name (_ADR, 0)
                Device (PRT1)
                {
                    Name (_ADR, 1)
                    // Windows' hub driver asks for this once the controller runs: the moment to power the keyboard. The rescan in M23L alone was a race
                    // that Windows 11 lost with all cores running. The rescan lets M23L try again.
                    Method (_UPC, 0, Serialized)
                    {
                        PWON ()
                        If ((PWOK != 1) && (NUPC < 6)) { NUPC++ Notify (\_SB, 0) }
                        Return (Package () { 0xFF, 0x09, 0, 0 })
                    }
                }
            }
        }
    }
}
