; C:\BENCH\RUNNER.AU3 - the Windows 98 bench runner (AutoIt 3.2.12.1).
;
; Started at logon by BENCH.AU3 in the StartUp folder. With no C:\BENCH\JOB.INI it
; does nothing, so the golden image boots to an idle desktop. With one, it renames
; it to JOB.RUN (a reboot never repeats a job), waits for the boot to settle, runs
; the test it names, writes C:\BENCH\RESULTS and powers Windows off.
;
; The host only writes JOB.INI into the run's disk copy before boot and reads
; RESULTS after power-off; nothing passes between them while the guest runs.
;
; RESULTS\STEPS.TXT  one line per step: tick ms <TAB> clock <TAB> event <TAB> detail
;                    (tick = GetTickCount; clock = the guest's local time: 86Box sets
;                    it from the host clock at start-up, then it runs on emulated time)
; RESULTS\RESULT.INI [result] key=value for every score and error

#include "C:\BENCH\TESTS\PREP.AU3"
#include "C:\BENCH\TESTS\IDLE.AU3"
#include "C:\BENCH\TESTS\Q3.AU3"
#include "C:\BENCH\TESTS\EXPLORE.AU3"
#include "C:\BENCH\TESTS\SUPERPI.AU3"
#include "C:\BENCH\TESTS\PRIME95.AU3"
#include "C:\BENCH\TESTS\UNREAL.AU3"
#include "C:\BENCH\TESTS\CINEBENCH.AU3"
#include "C:\BENCH\TESTS\3DMARK2K.AU3"
#include "C:\BENCH\TESTS\SANDRA.AU3"
#include "C:\BENCH\TESTS\3DMARK99.AU3"
#include "C:\BENCH\TESTS\FINALR.AU3"
#include "C:\BENCH\TESTS\WINBENCH.AU3"
#include "C:\BENCH\TESTS\AIDA64.AU3"
#include "C:\BENCH\TESTS\HALFLIFE.AU3"
#include "C:\BENCH\TESTS\ZIP7.AU3"
#include "C:\BENCH\TESTS\MEDIA.AU3"

Opt("TrayIconHide", 1)
Opt("WinTitleMatchMode", 2)

Global Const $BENCH = "C:\BENCH"
Global Const $RES = $BENCH & "\RESULTS"
Global Const $JOBFILE = $BENCH & "\JOB.INI"
Global Const $JOB = $BENCH & "\JOB.RUN"

If Not FileExists($JOBFILE) Then Exit
FileMove($JOBFILE, $JOB, 1)
DirCreate($RES)

LogStep("runner", "start autoit=" & @AutoItVersion & " os=" & @OSVersion)
Global $test = IniRead($JOB, "job", "test", "")
Global $settle = Number(IniRead($JOB, "job", "settle_s", "20"))
Global $poweroff = Number(IniRead($JOB, "job", "poweroff", "1"))
FileCopy($JOB, $RES & "\JOB.INI", 1)

; Let the boot finish (disk cache, tray icons, drivers) before measuring anything.
LogStep("settle", $settle & " s")
Sleep($settle * 1000)

; [bgaudio] wav=1: Winamp plays C:\BENCH\BG.WAV (put there by the host) on repeat,
; minimized, through the whole job: sound card, DMA and the host audio path stay busy
; while the tests run, and a paced run shows whether the emulator keeps up with both.
If JobOpt("bgaudio", "wav", "") = "1" Then
	Local $wadir = @ProgramFilesDir & "\Winamp"
	IniWrite($wadir & "\Winamp.ini", "Winamp", "repeat", "1")
	Run('"' & $wadir & '\winamp.exe" "' & $BENCH & '\BG.WAV"', $wadir, @SW_MINIMIZE)
	Sleep(5000)
	LogStep("bgaudio", "winamp pid=" & ProcessExists("winamp.exe"))
EndIf

; [job] test is one test or several separated by commas, run in that order in this
; boot with [job] gap_s (default 5) between them.
Global $tests = StringSplit($test, ",")
Global $gap = Number(IniRead($JOB, "job", "gap_s", "5"))
For $ti = 1 To $tests[0]
	If $ti > 1 Then Sleep($gap * 1000)
	RunTest(StringStripWS($tests[$ti], 3))
Next

If ProcessExists("winamp.exe") Then ProcessClose("winamp.exe")
LogStep("runner", "end")
FileMove($JOB, $BENCH & "\JOB.DONE", 1)
If $poweroff Then
	LogStep("poweroff", "")
	; 1 = shut down + 4 = force (a program a test left open must not stop it with a
	; "save changes?" prompt; the results are written by now) + 8 = power off
	Shutdown(13)
EndIf

; ---------------------------------------------------------------------------

Func Tick()
	Local $r = DllCall("kernel32.dll", "dword", "GetTickCount")
	If @error Then Return -1
	Return $r[0]
EndFunc

; Local time with milliseconds from GetLocalTime (AutoIt 3.2.12 has no @MSEC).
Func Clock()
	Local $st = DllStructCreate("ushort[8]")
	DllCall("kernel32.dll", "none", "GetLocalTime", "ptr", DllStructGetPtr($st))
	Return StringFormat("%04d-%02d-%02d %02d:%02d:%02d.%03d", DllStructGetData($st, 1, 1), DllStructGetData($st, 1, 2), _
			DllStructGetData($st, 1, 4), DllStructGetData($st, 1, 5), DllStructGetData($st, 1, 6), _
			DllStructGetData($st, 1, 7), DllStructGetData($st, 1, 8))
EndFunc

; Append one line and close the file, so a hang loses at most the line in progress.
Func LogStep($event, $detail)
	Local $h = FileOpen($RES & "\STEPS.TXT", 1)
	FileWriteLine($h, Tick() & @TAB & Clock() & @TAB & $event & @TAB & $detail)
	FileClose($h)
EndFunc

Func Result($key, $value)
	IniWrite($RES & "\RESULT.INI", "result", $key, $value)
	LogStep("result", $key & "=" & $value)
EndFunc

; A job option: [section] key in JOB.RUN, or the default.
Func JobOpt($section, $key, $default)
	Return IniRead($JOB, $section, $key, $default)
EndFunc

; A window's class name.
Func ClassOf($h)
	Local $r = DllCall("user32.dll", "int", "GetClassNameA", "hwnd", $h, "str", "", "int", 256)
	If @error Then Return "?"
	Return $r[2]
EndFunc

Func RunTest($name)
	LogStep("test", $name)
	Switch $name
		Case "prep"
			TestPrep()
		Case "idle"
			TestIdle()
		Case "q3"
			TestQ3()
		Case "explore"
			TestExplore()
		Case "superpi"
			TestSuperPI()
		Case "prime95"
			TestPrime95()
		Case "unreal"
			TestUnreal()
		Case "cinebench"
			TestCinebench()
		Case "3dmark2000"
			Test3DMark2000()
		Case "sandra"
			TestSandra()
		Case "3dmark99"
			Test3DMark99()
		Case "finalreality"
			TestFinalReality()
		Case "winbench"
			TestWinBench()
		Case "aida64"
			TestAida64()
		Case "halflife"
			TestHalfLife()
		Case "7zip"
			Test7Zip()
		Case "media"
			TestMedia()
		Case Else
			Result("error", "unknown test '" & $name & "'")
	EndSwitch
EndFunc
