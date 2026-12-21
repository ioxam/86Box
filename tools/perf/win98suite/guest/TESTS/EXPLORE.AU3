; explore: start a program and log what a test would have to drive: its windows,
; their text and controls, and each menu tree. For writing new tests.
;   [explore] run=<command line>  dir=<working folder>  wait_s=<seconds, default 10>
;             menu=<item>|<item>... optional: then pick this menu path and log again
;             press=<window title>|<button text>;... optional, first: click these
;                    buttons by text (ControlClick), each followed by wait_s
;             clicks=<x>,<y>;<x>,<y>... optional: then left-click these screen points,
;                    each followed by wait_s (screen pixels, as in the host's frames)
; Each wait is a show window (explore1, explore2, ...), so run.py OCRs the screen.
Func TestExplore()
	Local $cmd = JobOpt("explore", "run", "")
	Local $dir = JobOpt("explore", "dir", "")
	Local $wait = Number(JobOpt("explore", "wait_s", "10"))
	Local $menu = JobOpt("explore", "menu", "")
	If $cmd = "" Then
		Result("explore_error", "no [explore] run=")
		Return
	EndIf
	Local $pid = Run($cmd, $dir)
	LogStep("explore", "run " & $cmd & " -> pid " & $pid)
	If $pid = 0 Then
		Result("explore_error", "did not start")
		Return
	EndIf
	Local $n = 1
	ExploreHold($wait, $n)
	Local $main = ExploreWindows($pid)
	Local $press = JobOpt("explore", "press", "")
	If $press <> "" Then
		Local $btns = StringSplit($press, ";")
		For $i = 1 To $btns[0]
			Local $wb = StringSplit($btns[$i], "|")
			If $wb[0] <> 2 Then ContinueLoop
			WinWait($wb[1], "", 15)
			WinActivate($wb[1])
			LogStep("explore", "press '" & $wb[1] & "' " & $wb[2] & " -> " & ControlClick($wb[1], "", $wb[2]))
			$n += 1
			ExploreHold($wait, $n)
			Local $m2 = ExploreWindows($pid)
			If $m2 <> "" Then $main = $m2
		Next
	EndIf
	If $menu <> "" And $main <> "" Then
		Local $path = StringSplit($menu, "|")
		Local $ok
		Switch $path[0]
			Case 1
				$ok = WinMenuSelectItem($main, "", $path[1])
			Case 2
				$ok = WinMenuSelectItem($main, "", $path[1], $path[2])
			Case Else
				$ok = WinMenuSelectItem($main, "", $path[1], $path[2], $path[3])
		EndSwitch
		LogStep("explore", "menu " & $menu & " -> " & $ok)
		$n += 1
		ExploreHold($wait, $n)
		ExploreWindows($pid)
	EndIf
	Local $clicks = JobOpt("explore", "clicks", "")
	If $clicks <> "" Then
		Local $pts = StringSplit($clicks, ";")
		For $i = 1 To $pts[0]
			Local $xy = StringSplit($pts[$i], ",")
			If $xy[0] <> 2 Then ContinueLoop
			MouseClick("left", Number($xy[1]), Number($xy[2]), 1, 0)
			LogStep("explore", "click " & $xy[1] & "," & $xy[2])
			$n += 1
			ExploreHold($wait, $n)
			ExploreWindows($pid)
			LogStep("clipboard", StringReplace(StringReplace(ClipGet(), @CR, ""), @LF, " | "))
		Next
	EndIf
	ProcessClose($pid)
	Result("explore", "done")
EndFunc

; Log every visible top-level window of $pid; return the handle of the first one with a menu.
Func ExploreWindows($pid)
	Local $main = ""
	Local $list = WinList()
	For $i = 1 To $list[0][0]
		Local $h = $list[$i][1]
		If WinGetProcess($h) <> $pid Or Not BitAND(WinGetState($h), 2) Then ContinueLoop
		Local $pos = WinGetPos($h)
		LogStep("window", "'" & $list[$i][0] & "' class=" & ClassOf($h) & " pos=" & $pos[0] & "," & $pos[1] & " " & $pos[2] & "x" & $pos[3])
		LogStep("text", StringReplace(StringReplace(WinGetText($h), @CR, ""), @LF, " | "))
		LogStep("controls", StringReplace(WinGetClassList($h), @LF, " "))
		Local $m = DllCall("user32.dll", "long", "GetMenu", "hwnd", $h)
		If Not @error And $m[0] <> 0 Then
			If $main = "" Then $main = $h
			ExploreMenu($m[0], "")
		EndIf
	Next
	Return $main
EndFunc

Func ExploreMenu($hmenu, $prefix)
	Local $n = DllCall("user32.dll", "int", "GetMenuItemCount", "long", $hmenu)
	For $i = 0 To $n[0] - 1
		; MF_BYPOSITION = 0x400
		Local $s = DllCall("user32.dll", "int", "GetMenuStringA", "long", $hmenu, "int", $i, "str", "", "int", 256, "int", 0x400)
		Local $label = $prefix & $s[3]
		Local $sub = DllCall("user32.dll", "long", "GetSubMenu", "long", $hmenu, "int", $i)
		If $sub[0] <> 0 Then
			ExploreMenu($sub[0], $label & " > ")
		ElseIf $s[3] <> "" Then
			LogStep("menu", $label)
		EndIf
	Next
EndFunc

; Wait with the screen as it is, marked as a show window for OCR on the host.
Func ExploreHold($seconds, $n)
	LogStep("show", "explore" & $n)
	Sleep($seconds * 1000)
	LogStep("hide", "explore" & $n)
EndFunc
