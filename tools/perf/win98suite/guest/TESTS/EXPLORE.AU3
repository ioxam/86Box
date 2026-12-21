; explore: start a program and log what a test would have to drive: its windows,
; their text and controls, and each menu tree. For writing new tests.
;   [explore] run=<command line>  dir=<working folder>  wait_s=<seconds, default 10>
;             menu=<item>|<item>... optional: then pick this menu path and log again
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
	Sleep($wait * 1000)
	Local $main = ExploreWindows($pid)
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
		Sleep($wait * 1000)
		ExploreWindows($pid)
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
