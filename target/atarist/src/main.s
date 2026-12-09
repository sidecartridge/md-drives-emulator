; Firmware loader from cartridge
; (C) 2023-2025 by Diego Parrilla
; License: GPL v3

; Some technical info about the header format https://www.atari-forum.com/viewtopic.php?t=14086

; $FA0000 - CA_MAGIC. Magic number, always $abcdef42 for ROM cartridge. There is a special magic number for testing: $fa52235f.
; $FA0004 - CA_NEXT. Address of next program in cartridge, or 0 if no more.
; $FA0008 - CA_INIT. Address of optional init. routine. See below for details.
; $FA000C - CA_RUN. Address of program start. All optional inits are done before. This is required only if program runs under GEMDOS.
; $FA0010 - CA_TIME. File's time stamp. In GEMDOS format.
; $FA0012 - CA_DATE. File's date stamp. In GEMDOS format.
; $FA0014 - CA_SIZE. Lenght of app. in bytes. Not really used.
; $FA0018 - CA_NAME. DOS/TOS filename 8.3 format. Terminated with 0 .

; CA_INIT holds address of optional init. routine. Bits 24-31 aren't used for addressing, and ensure in which moment by system init prg. will be initialized and/or started. Bits have following meanings, 1 means execution:
; bit 24: Init. or start of cartridge SW after succesfull HW init. System variables and vectors are set, screen is set, Interrupts are disabled - level 7.
; bit 25: As by bit 24, but right after enabling interrupts on level 3. Before GEMDOS init.
; bit 26: System init is done until setting screen resolution. Otherwise as bit 24.
; bit 27: After GEMDOS init. Before booting from disks.
; bit 28: -
; bit 29: Program is desktop accessory - ACC .
; bit 30: TOS application .
; bit 31: TTP

ROM4_ADDR			equ $FA0000
FRAMEBUFFER_ADDR	equ $FA8000
FRAMEBUFFER_SIZE 	equ 8000	; 8Kbytes of a 320x200 monochrome screen
SCREEN_SIZE			equ (-4096)	; Use the memory before the screen memory to store the copied code
COLS_HIGH			equ 20		; 16 bit columns in the ST
ROWS_HIGH			equ 200		; 200 rows in the ST
BYTES_ROW_HIGH		equ 80		; 80 bytes per row in the ST
PRE_RESET_WAIT		equ $FFFFF
TRANSTABLE			equ $FA0800	; Translation table for high resolution
GEMDRIVE			equ $FA1000 ; GEMDRIVE address
FLOPPYEMUL 			equ $FA2A00 ; Floppy emulation address
RTCEMUL 			equ $FA3600 ; RTC emulation address
ACSIEMUL 			equ $FA5400 ; ACSI emulation address
POOLFIX 			equ $FA4C00 ; GEMDOS pool fix (TOS 1.04 and 1.06)

; Reservation carved below _membot before GEMDOS init so TOS never hands
; this region out as TPA. Holds the BCB pool (8 BCBs × 4096 B on stock
; TOS 2.06 / 1.62, plus a 2 KB safety margin). Must match the same
; constant on the ACSI side (acsi.s).
ACSIEMUL_BCB_POOL_BYTES		equ (32*1024+2*1024)
ACSIEMUL_SVAR_ENABLED_ADDR	equ $FAA408
ACSIEMUL_SVAR_ENABLED_VALUE	equ $FFFFFFFF
ACSIEMUL_SVAR_DISABLED_VALUE equ $DEAD0000
ACSIEMUL_BCB_MAGIC			equ $AC514BCB

; If 1, the display will not use the framebuffer and will write directly to the
; display memory. This is useful to reduce the memory usage in the rp2040
; When not using the framebuffer, the endianess swap must be done in the atari ST
DISPLAY_BYPASS_FRAMEBUFFER 	equ 1

CMD_NOP				equ 0		; No operation command
CMD_RESET			equ 1		; Reset command
CMD_BOOT_GEM		equ 2		; Boot GEM command
CMD_TERMINAL		equ 3		; Terminal command
CMD_START 			equ 4  		; Continue boot process and emulation


_conterm			equ $484	; Conterm device number

; Constants needed for the commands
RANDOM_TOKEN_ADDR:        equ (ROM4_ADDR + $F000) 	      ; Random token address at $FAF000
RANDOM_TOKEN_SEED_ADDR    equ (RANDOM_TOKEN_ADDR + 4) 	  ; RANDOM_TOKEN_ADDR + 4 bytes
RANDOM_TOKEN_POST_WAIT    equ $1                          ; Wait this cycles after the random number generator is ready
COMMAND_TIMEOUT        	  equ $00006FFF ; Timeout for commands (must cover batch SD reads)
COMMAND_WRITE_TIMEOUT     equ $00006FFF ; Timeout for the command with large payload

SHARED_VARIABLES:     	  equ (RANDOM_TOKEN_ADDR + (16 * 4)); random token + 16*4 bytes to the shared variables area

ROMCMD_START_ADDR:        equ $FB0000					  ; We are going to use ROM3 address
CMD_MAGIC_NUMBER    	  equ ($ABCD) 					  ; Magic number header to identify a command
CMD_RETRIES_COUNT	  	  equ 3						  ; Number of retries for the command
CMD_SET_SHARED_VAR		  equ 1							  ; This is a fake command to set the shared variables
														  ; Used to store the system settings
; App commands for the terminal
APP_TERMINAL 				equ $0 ; The terminal app

; App terminal commands
APP_TERMINAL_START   		equ $0 ; Start terminal command
APP_TERMINAL_KEYSTROKE 		equ $1 ; Keystroke command

_dskbufp                equ $4c6                            ; Address of the disk buffer pointer    


	include inc/sidecart_macros.s
	include inc/tos.s

; Macros
; XBIOS Vsync wait
vsync_wait          macro
					move.w #37,-(sp)
					trap #14
					addq.l #2,sp
                    endm    

; XBIOS GetRez
; Return the current screen resolution in D0
get_rez				macro
					move.w #4,-(sp)
					trap #14
					addq.l #2,sp
					endm

; XBIOS Get Screen Base
; Return the screen memory address in D0
get_screen_base		macro
					move.w #2,-(sp)
					trap #14
					addq.l #2,sp
					endm

; Check the left or right shift key. If pressed, exit.
check_shift_keys	macro
					move.w #-1, -(sp)			; Read all key status
					move.w #$b, -(sp)			; BIOS Get shift key status
					trap #13
					addq.l #4,sp

					btst #1,d0					; Left shift skip and boot GEM
					bne boot_gem

					btst #0,d0					; Right shift skip and boot GEM
					bne boot_gem

					endm

; Check the keys pressed
check_keys			macro

					gemdos	Cconis,2		; Check if a key is pressed
					tst.l d0
					beq .\@no_key

					gemdos	Cnecin,2		; Read the key pressed

					cmp.b #27, d0		; Check if the key is ESC
					beq .\@esc_key	; If it is, send terminal command

					move.l d0, d3
					send_sync APP_TERMINAL_KEYSTROKE, 4

					bra .\@no_key
.\@esc_key:
					send_sync APP_TERMINAL_START, 0

.\@no_key:

					endm

; The Mega STE's setting as megaste_take found it, and its word off the stack.
; This runs from the copy in RAM: nothing PC-relative outside it.
megaste_hand_back	macro
					tst.b (sp)
					beq.s .\@megaste_none
					move.b 1(sp), MEGASTE_SPEED_CACHE_REG.w
.\@megaste_none:
					addq.l #2, sp
					endm

; The console setting as start_rom_code found it, off the stack.
restore_conterm		macro
					move.b (sp)+, _conterm.w
					endm

check_commands		macro
					move.l (FRAMEBUFFER_ADDR + FRAMEBUFFER_SIZE), d6	; Store in the D6 register the remote command value
					cmp.l #CMD_RESET, d6		; Check if the command is a reset
					beq .reset					; If it is, reset the computer
					cmp.l #CMD_BOOT_GEM, d6		; Check if the command is to boot GEM
					beq boot_gem				; If it is, boot GEM
					cmp.l #CMD_START, d6		; Check if the command is to continue booting
					beq rom_function			; If it is, continue booting with the emulation

					; If we are here, the command is a NOP
					; If the command is a NOP, check the keys to send terminal commands
					check_keys
.\@bypass:
					endm

	section

;Rom cartridge

	org ROM4_ADDR

	dc.l $abcdef42 					; magic number
first:
	dc.l cart_early_header			; CA_NEXT -> pre-GEMDOS reservation header
	dc.l $08000000 + pre_auto		; After GEMDOS init (before booting from disks)
	dc.l 0
	dc.w GEMDOS_TIME 				;time
	dc.w GEMDOS_DATE 				;date
	dc.l end_pre_auto - pre_auto
	dc.b "TERM",0
    even

pre_auto:
; Wait for one second to allow the system to initialize
	print start_msg
	wait_sec
	wait_sec

; On a Mega STE, the cache off until the cartridge hands over to TOS: the setup
; menu and the drivers' start talk to the cartridge all along. The word under
; the return address keeps the setting (megaste_take, megaste_hand_back).
	clr.w -(sp)
	bsr megaste_take

; Get the screen memory address to display
	get_screen_base
	move.l d0, a2

	lea SCREEN_SIZE(a2), a2		; Move to the end of the screen memory
	move.l a2, a3				; Save the screen memory address in A3
	; Copy the code out of the ROM to avoid unstable behavior
    move.l #end_rom_code - start_rom_code, d6
    lea start_rom_code, a1    ; a1 points to the start of the code in ROM
    lsr.w #2, d6
    subq #1, d6
.copy_rom_code:
    move.l (a1)+, (a2)+
    dbf d6, .copy_rom_code
	jmp (a3)

; The word the caller pushed takes a flag and the Mega STE's speed and cache
; register, and the cache is turned off; the speed stays. Nothing has written
; the machine type into the shared variables yet, so the cookie says.
megaste_take:
	move.l _p_cookies.w, d0
	beq.s .megaste_take_done
	move.l d0, a0
.megaste_take_next:
	move.l (a0)+, d0
	beq.s .megaste_take_done
	cmp.l #'_MCH', d0
	beq.s .megaste_take_mch
	addq.w #4, a0
	bra.s .megaste_take_next
.megaste_take_mch:
	cmp.l #COOKIE_JAR_MEGASTE, (a0)
	bne.s .megaste_take_done
	st 4(sp)							; a setting to put back
	move.b MEGASTE_SPEED_CACHE_REG.w, 5(sp)
	bclr #0, MEGASTE_SPEED_CACHE_REG.w
.megaste_take_done:
	rts

start_rom_code:
; We assume the screen memory address is in D0 after the get_screen_base call
	move.l d0, a6				; Save the screen memory address in A6

; Enable bconin to return shift key status. The setting as TOS left it goes on
; the stack, over the Mega STE's word, and back before TOS boots on
; (restore_conterm): with the bit set, Bconin and GEMDOS's character input put
; the shift keys' state in bits 24-31 of every key, which games that compare
; the scancode's word do not expect.
	move.b _conterm.w, -(sp)
	or.b #%1000, _conterm.w

; Check if reset after power on or reset button
	moveq.l #0, d1                       ; Set the payload size of the command
	move.w #$400,d0                      ; Send the reset command to the cartridge CMD_RESET_GEM
	bsr send_sync_command_to_sidecart    ; Send the command to the Multi-device
	tst.w d0
	beq.s .get_resolution		; If the command is supported, we jump to the GEMDRIVE emulation core
	wait_sec
	bra rom_function			


; Get the resolution of the screen
.get_resolution:
	get_rez
	cmp.w #2, d0				; Check if the resolution is 640x400 (high resolution)
	beq .print_loop_high		; If it is, print the message in high resolution

.print_loop_low:
	vsync_wait

; We must move from the cartridge ROM to the screen memory to display the messages
	move.l a6, a0				; Set the screen memory address in a0
	move.l #FRAMEBUFFER_ADDR, a1			; Set the cartridge ROM address in a1
	move.l #((FRAMEBUFFER_SIZE / 2) -1), d0			; Set the number of words to copy
.copy_screen_low:
	move.w (a1)+ , d1			; Copy a word from the cartridge ROM
	ifne DISPLAY_BYPASS_FRAMEBUFFER == 1
	rol.w #8, d1				; swap high and low bytes
	endif
	move.w d1, d2				; Copy the word to d2
	swap d2						; Swap the bytes
	move.w d1, d2				; Copy the word to d2
	move.l d2, (a0)+			; Copy the word to the screen memory
	move.l d2, (a0)+			; Copy the word to the screen memory
	dbf d0, .copy_screen_low    ; Loop until all the message is copied

; Check the different commands and the keyboard
	check_commands

	bra .print_loop_low		; Continue printing the message

.print_loop_high:
	vsync_wait

; We must move from the cartridge ROM to the screen memory to display the messages
	move.l a6, a1				; Set the screen memory address in a1
	move.l a6, a2
	lea BYTES_ROW_HIGH(a2), a2	; Move to the next line in the screen
	move.l #FRAMEBUFFER_ADDR, a0		; Set the cartridge ROM address in a0
	move.l #TRANSTABLE, a3		; Set the translation table in a3
	move.l #(ROWS_HIGH -1), d0	; Set the number of rows to copy - 1
.copy_screen_row_high:
	move.l #(COLS_HIGH -1), d1	; Set the number of columns to copy - 1 
.copy_screen_col_high:
	move.w (a0)+ , d2			; Copy a word from the cartridge ROM

	ifne DISPLAY_BYPASS_FRAMEBUFFER == 1
	rol.w #8, d2				; swap high and low bytes
	endif

	move.w d2, d3				; Copy the word to d3
	and.w #$FF00, d3			; Mask the high byte
	lsr.w #7, d3				; Shift the high byte 7 bits to the right
	move.w (a3, d3.w), d4		; Translate the high byte
	swap d4						; Swap the words

	and.w #$00FF, d2			; Mask the low byte
	add.w d2, d2				; Double the low byte
	move.w (a3, d2.w), d4		; Translate the low byte

	move.l d4, (a1)+			; Copy the word to the screen memory
	move.l d4, (a2)+			; Copy the word to the screen memory

	dbf d1, .copy_screen_col_high   ; Loop until all the message is copied

	lea BYTES_ROW_HIGH(a1), a1	; Move to the next line in the screen
	lea BYTES_ROW_HIGH(a2), a2	; Move to the next line in the screen

	dbf d0, .copy_screen_row_high   ; Loop until all the message is copied

; Check the different commands and the keyboard
	check_commands

	bra .print_loop_high		; Continue printing the message
	
.reset:
    move.l #PRE_RESET_WAIT, d6
.wait_me:
    subq.l #1, d6           ; Decrement the outer loop
    bne.s .wait_me          ; Wait for the timeout

	clr.l $420.w			; Invalidate memory system variables
	clr.l $43A.w
	clr.l $51A.w
	move.l $4.w, a0			; Now we can safely jump to the reset vector
	jmp (a0)
	nop
.end_reset_code_in_stack:

boot_gem:
	; If we get here, continue loading GEM
	restore_conterm
	megaste_hand_back
    rts

rom_function:
	restore_conterm		; the drivers and the boot sector see TOS's setting
	; The ACSI buffer pool must be reserved exactly when ACSI is on. The RP
	; marks ACSI off before the ST boots, from the saved setting, so the
	; pre-GEMDOS header gets it right unless the setting changed in the setup
	; menu: turned on with no pool, or turned off with the pool held. Then one
	; warm reset, and that boot's header sees the new setting. Only on TOS
	; 1.04-2.06, where ACSI works and the header runs (EmuTOS takes its pool
	; with Malloc; two Falcons hang around a second boot). The boot after the
	; reset matches, so this cannot repeat.
	move.l $4F2.w, a0					; _sysbase: the OS header
	cmp.l #'ETOS', $2C(a0)
	beq.s .rom_function_pool_ok
	move.w 2(a0), d0					; os_version
	cmp.w #$0104, d0
	blo.s .rom_function_pool_ok
	cmp.w #$0206, d0
	bhi.s .rom_function_pool_ok
	moveq #0, d1						; d1: 1 when the pool is there
	move.l $432.w, d0					; _membot
	sub.l #ACSIEMUL_BCB_POOL_BYTES, d0	; the pool's base, if it was reserved
	btst #0, d0
	bne.s .rom_function_pool_known		; odd: no pool there (and no long read)
	movea.l d0, a0
	cmp.l #ACSIEMUL_BCB_MAGIC, (a0)		; stamped by the header as acsi.s checks it
	bne.s .rom_function_pool_known
	cmp.l 4(a0), d0
	bne.s .rom_function_pool_known
	moveq #1, d1
.rom_function_pool_known:
	cmp.l #ACSIEMUL_SVAR_ENABLED_VALUE, ACSIEMUL_SVAR_ENABLED_ADDR
	bne.s .rom_function_acsi_not_on
	tst.w d1
	beq.s .rom_function_reset			; on, and no pool
	bra.s .rom_function_pool_ok
.rom_function_acsi_not_on:
	cmp.l #ACSIEMUL_SVAR_DISABLED_VALUE, ACSIEMUL_SVAR_ENABLED_ADDR
	bne.s .rom_function_pool_ok
	tst.w d1
	beq.s .rom_function_pool_ok			; off, and no pool
.rom_function_reset:
	clr.l $420.w						; memvalid
	clr.l $43A.w						; memval2
	clr.l $51A.w						; memval3
	move.l $4.w, a0
	jmp (a0)
.rom_function_pool_ok:
	; Place here your driver code
	; The pool fix must see the ROM's GEMDOS entry, so it goes before any
	; driver hooks the GEMDOS trap.
	jsr POOLFIX			; GEMDOS pool fix (TOS 1.04 and 1.06 only)
	; Floppy first, as on a real ST: it sets the boot drive to A: (and may
	; run the image's boot sector), then the emulated hard disks may set it
	; to C:, like a hard-disk driver loaded after the floppy boot.
	jsr FLOPPYEMUL		; Call the floppy emulation code
	jsr GEMDRIVE		; Jump to the GEMDRIVE code
	jsr ACSIEMUL		; Call the ACSI placeholder code
	jsr RTCEMUL 		; Call the RTC emulation code
	megaste_hand_back
	rts

; Shared functions included at the end of the file
; Don't forget to include the macros for the shared functions at the top of file
    include "inc/sidecart_functions.s"

start_msg: dc.b "Starting Multi-drive emulator...",$d,$a,0

end_rom_code:
end_pre_auto:
	even
	dc.l 0

; ---------------------------------------------------------------------------
; Second cart header: pre-GEMDOS memory reservation for ACSI BCB buffers.
; Fires on CA_INIT bit 26 (after resolution set, before GEMDOS init) so the
; reserved region never enters TOS's free pool. Placed OUTSIDE the
; start_rom_code..end_rom_code span so it isn't copied to screen RAM.
;
; Raises _membot only. _memtop and _phystop are untouched.
; ---------------------------------------------------------------------------
cart_early_header:
	dc.l 0								; CA_NEXT (end of chain)
	dc.l $04000000 + cart_early_init	; CA_INIT = bit 26 only
	dc.l 0								; CA_RUN
	dc.w GEMDOS_TIME
	dc.w GEMDOS_DATE
	dc.l end_cart_early_init - cart_early_init
	dc.b "ACSIRES",0
	even

cart_early_init:
	movem.l d0-d1/a0-a1, -(sp)			; TOS calls this during its own startup
	cmp.l #ACSIEMUL_SVAR_DISABLED_VALUE, ACSIEMUL_SVAR_ENABLED_ADDR
	beq.s .cart_early_done			; RP explicitly disabled ACSI — skip reservation
	move.l $432.w, d0					; d0 = _membot
	beq.s .cart_early_done
	move.l memtop.w, d1					; require pool room after shift
	sub.l d0, d1						; d1 = current pool size
	cmp.l #(ACSIEMUL_BCB_POOL_BYTES+$10000), d1
	bls.s .cart_early_done
	add.l #3, d0						; long-align pool base upward
	and.l #$FFFFFFFC, d0
	move.l d0, a0						; a0 = aligned pool base
	move.l a0, a1						; clear the pool: what a previous session
	move.w #((ACSIEMUL_BCB_POOL_BYTES/4)-1), d1	; left here is not ours to keep
.cart_early_clear:
	clr.l (a1)+
	dbf d1, .cart_early_clear
	move.l #ACSIEMUL_BCB_MAGIC, (a0)	; stamp magic at aligned pool base
	move.l a0, 4(a0)					; and the base itself: a stamp left at another
										; address by an earlier session cannot pass
	add.l #ACSIEMUL_BCB_POOL_BYTES, d0	; d0 = aligned base + pool
	move.l d0, $432.w					; _membot raised (POOL is 4-aligned, so d0 stays aligned)
.cart_early_done:
	movem.l (sp)+, d0-d1/a0-a1
	rts
end_cart_early_init:
