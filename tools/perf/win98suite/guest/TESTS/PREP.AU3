; prep: run once by golden.py to turn the installed image into the golden image.
; Uses Windows' own APIs (registry, file attributes); golden.py checks the result
; offline afterwards.
;   - Startup programs that run in the background: off
;   - Task Scheduler: off
;   - Power scheme "Always On" (3) with idle, monitor and disk timeouts at never
;   - Screen saver: off
;   - Delayed (write-behind) disk writes: off, so results reach the disk at once
;   - ScanDisk after an unclean shutdown (MSDOS.SYS AutoScan): off
Func TestPrep()
	Local $run = "HKLM\Software\Microsoft\Windows\CurrentVersion\Run"
	Local $names[5] = ["ScanRegistry", "TaskMonitor", "3dfx Tools", "3dfx Task Manager", "WinampAgent"]
	For $i = 0 To 4
		PrepDel($run, $names[$i])
	Next
	PrepDel("HKLM\Software\Microsoft\Windows\CurrentVersion\RunServices", "SchedulingAgent")

	; Power: scheme 3, every timeout 0 (never) in its USER_POWER_POLICY:
	; IdleTimeoutAc/Dc at bytes 28/32, VideoTimeoutAc/Dc 56/60, SpindownTimeoutAc/Dc 64/68.
	Local $pc = "HKCU\Control Panel\PowerCfg"
	RegWrite($pc, "CurrentPowerPolicy", "REG_SZ", "3")
	LogStep("prep", "CurrentPowerPolicy=3 err=" & @error)
	Local $key = $pc & "\PowerPolicies\3"
	Local $pol = RegRead($key, "Policies")
	If @error Then
		Result("prep_error", "no power scheme 3")
	Else
		; RegRead gives REG_BINARY as hex text, without "0x" in this AutoIt version.
		Local $hex = String($pol)
		If StringLeft($hex, 2) = "0x" Then $hex = StringTrimLeft($hex, 2)
		LogStep("prep", "power scheme 3 before=" & $hex)
		If StringLen($hex) <> 160 Then
			Result("prep_error", "power scheme 3 is " & (StringLen($hex) / 2) & " bytes, not 80")
		Else
			Local $offs[6] = [28, 32, 56, 60, 64, 68]
			For $i = 0 To 5
				$hex = StringLeft($hex, $offs[$i] * 2) & "00000000" & StringTrimLeft($hex, $offs[$i] * 2 + 8)
			Next
			RegWrite($key, "Policies", "REG_BINARY", Binary("0x" & $hex))
			LogStep("prep", "power scheme 3 after=" & $hex & " err=" & @error)
		EndIf
	EndIf

	RegWrite("HKCU\Control Panel\Desktop", "ScreenSaveActive", "REG_SZ", "0")
	LogStep("prep", "ScreenSaveActive=0 err=" & @error)

	RegWrite("HKLM\System\CurrentControlSet\Control\FileSystem", "DriveWriteBehind", "REG_BINARY", Binary("0x00000000"))
	LogStep("prep", "DriveWriteBehind=0 err=" & @error)

	Local $attr = FileGetAttrib("C:\MSDOS.SYS")
	FileSetAttrib("C:\MSDOS.SYS", "-RSH")
	IniWrite("C:\MSDOS.SYS", "Options", "AutoScan", "0")
	LogStep("prep", "MSDOS.SYS AutoScan=" & IniRead("C:\MSDOS.SYS", "Options", "AutoScan", "?"))
	FileSetAttrib("C:\MSDOS.SYS", "+" & StringReplace(StringReplace($attr, "A", ""), "N", ""))

	Result("prep", "done")
EndFunc

Func PrepDel($key, $name)
	Local $r = RegDelete($key, $name)
	LogStep("prep", "delete " & $key & " " & $name & " -> " & $r)
EndFunc
