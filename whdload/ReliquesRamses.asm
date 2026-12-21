;*---------------------------------------------------------------------------
;  Les Reliques de Ramsès II (Amiga AGA) - slave WHDLoad
;  (c) 2026 ALONSO Stéphane [Fanou]
;
;  Démarre le Kickstart 3.1 émulé par WHDLoad (kick31.s, domaine public, de Wepl), puis lance
;  le programme « ramses » du dossier « jeu » (le disque virtuel de HDINIT), comme une
;  startup-sequence. Le jeu charge ses fichiers par le DOS, puis prend la machine (FanouAGA).
;  Quand il rend la main (Échap à l'écran titre), WHDLoad s'arrête. F10 quitte à tout moment.
;  Assemblé par vasm (make whdload) avec les fichiers de WHDLoad_dev (whdload.de).
;---------------------------------------------------------------------------*

	INCLUDE	whdload.i
	INCLUDE	whdmacros.i
	INCLUDE	lvo/dos.i

CHIPMEMSIZE	= $200000	;2 Mo de chip, comme un A1200
FASTMEMSIZE	= $400000	;4 Mo de fast
NUMDRIVES	= 1
WPDRIVES	= %0000

BOOTDOS				;lance le programme (_bootdos)
CACHECHIP			;cache instructions
HDINIT				;le disque virtuel (dossier « jeu »)
INITAGA				;le chipset AGA
IOCACHE		= 4096
SETKEYBOARD			;le clavier de l'hôte
QUIT_AFTER_PROGRAM_EXIT

slv_Version	= 19
slv_Flags	= WHDLF_Examine
slv_keyexit	= $59		;F10

	INCLUDE	whdload/kick31.s

slv_CurrentDir	dc.b	"jeu",0
slv_name	dc.b	"Les Reliques de Ramses II (AGA)",0
slv_config	= slv_base
slv_copy	dc.b	"2026 ALONSO Stephane [Fanou]",0
slv_info	dc.b	"version Amiga AGA, FanouAGA",10
		dc.b	"F10 : quitter",0
	EVEN

;============================================================================

_bootdos	move.l	(_resload,pc),a2	;A2 = resload
		moveq	#OLTAG_DOS,d0
		move.l	(4),a6
		jsr	(_LVOTaggedOpenLibrary,a6)
		move.l	d0,a6			;A6 = dosbase
		lea	(_program,pc),a0
		move.l	a0,d1
		jsr	(_LVOLoadSeg,a6)
		move.l	d0,d7			;D7 = le programme
		beq	.erreur
		move.l	d7,a1
		add.l	a1,a1
		add.l	a1,a1
		moveq	#_args_end-_args,d0
		lea	(_args,pc),a0
		jsr	(4,a1)			;le jeu
		pea	TDREASON_OK
		move.l	(_resload,pc),a2
		jmp	(resload_Abort,a2)

.erreur		jsr	(_LVOIoErr,a6)
		pea	(_program,pc)
		move.l	d0,-(a7)
		pea	TDREASON_DOSREAD
		jmp	(resload_Abort,a2)

_program	dc.b	"ramses",0
_args		dc.b	10
_args_end
	EVEN
