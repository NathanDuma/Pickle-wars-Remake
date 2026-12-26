/*
 * Pickle Wars ROM header, from the NuSystem sample nu0 (Modern SDK). Changes:
 * the name, the Advanced Homebrew header ("ED"), region-free, and the save
 * type (256 Kbit SRAM) so emulators and the EverDrive know it.
 */
/*
 * ROM header
 */

.byte  0x80, 0x37, 0x12, 0x40   /* PI BSD Domain 1 Configuration */
.word  0x0000000F               /* Clockrate setting*/
.word  __start                  /* Entrypoint */

.byte  0x00, 0x00               /* Unused */
.byte  20                       /* SDK Revision (Hardware, "2.0")*/
.ascii "L"                      /* SDK Revision (Software, "L")*/

.word  0x00000000, 0x00000000   /* Checksums (Overwritten by makemask) */
.word  0x00000000, 0x00000000   /* Unused */
.ascii "PICKLE WARS         "   /* Internal ROM name (Max 20 characters, and must be EXACTLY 20 characters.) */
                                /* If your ROM name is shorter than 20 characters, 
                                pad the string with spaces to 20. */

/* Advanced Homebrew ROM Header starts here */
/* For documentation regarding the format read */
/* https://n64brew.dev/wiki/ROM_Header#Advanced_Homebrew_ROM_Header */

.byte  0x00                     /* Advanced Homebrew ROM Header: Expected controller hardware for port 1 */
.byte  0x00                     /* Advanced Homebrew ROM Header: Expected controller hardware for port 2 */
.byte  0x00                     /* Advanced Homebrew ROM Header: Expected controller hardware for port 3 */
.byte  0x00                     /* Advanced Homebrew ROM Header: Expected controller hardware for port 4 */
/* Game ID (EXAMPLE: "NSME") Begins here */
.byte  0x00, 0x00, 0x00         /* Unused */
.ascii "N"                      /* Cartridge Type ("N")*/
.ascii "ED"                     /* Cartridge ID: "ED" = Advanced Homebrew ROM Header */
.ascii "A"                      /* Region: A = all regions */
.byte  0x31                     /* Advanced Homebrew ROM Header: savetype 3 = 256 Kbit SRAM (high nibble); bit 0 = uses the cartridge's clock. Not EEPROM: an EverDrive has no clock for a game with EEPROM saves */
