# SPDX-License-Identifier: GPL-3.0-only
# windows.ps1 WHAT ...: the mouse and the keyboard of Windows, for drive.sh.
$ErrorActionPreference = "Stop"
[Console]::OutputEncoding = [Text.Encoding]::UTF8
Add-Type @"
using System;
using System.Runtime.InteropServices;
public static class Win {
  public struct Point { public int X, Y; }
  [StructLayout(LayoutKind.Sequential)]
  public struct Key { public ushort Code, Scan; public uint Flags, Time; public IntPtr Extra; }
  [StructLayout(LayoutKind.Explicit, Size = 40)]
  public struct Input { [FieldOffset(0)] public uint Type; [FieldOffset(8)] public Key Key; }
  [DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
  [DllImport("user32.dll", CharSet = CharSet.Unicode)]
  public static extern IntPtr FindWindow(string type, string title);
  [DllImport("user32.dll")] public static extern bool ClientToScreen(IntPtr w, ref Point p);
  [DllImport("user32.dll")] public static extern bool SetCursorPos(int x, int y);
  [DllImport("user32.dll")]
  public static extern void mouse_event(uint flags, int x, int y, int data, UIntPtr extra);
  [DllImport("user32.dll")] public static extern uint SendInput(uint count, Input[] all, int size);
  // a key, with what a real keyboard sends, or a letter of any keyboard
  public static void Press(ushort code, char letter) {
    uint kind = code == 0 ? 4u : code == 37 ? 1u : 0u; // unicode, or not in the numeric part
    ushort scan = code == 0 ? letter : code == 8 ? (ushort)14 : code == 13 ? (ushort)28 : (ushort)75;
    for (uint up = 0; up <= 2; up += 2) {
      var i = new Input { Type = 1 };
      i.Key = new Key { Code = code, Scan = scan, Flags = up | kind };
      if (SendInput(1, new[] { i }, Marshal.SizeOf(typeof(Input))) != 1)
        throw new Exception("SendInput was refused");
    }
  }
}
"@
[void][Win]::SetProcessDPIAware()

function Find([string]$title) {
  $script:window = [Win]::FindWindow([NullString]::Value, $title)
  if ($window -eq [IntPtr]::Zero) { throw "there is no window called $title" }
}
function Place { # of the inside of the window
  $p = New-Object Win+Point
  [void][Win]::ClientToScreen($window, [ref]$p)
  $p
}
function Mouse([uint32]$flags, [int]$data = 0) {
  [Win]::mouse_event($flags, 0, 0, $data, [UIntPtr]::Zero)
  Start-Sleep -Milliseconds 100
}

$what = $args[0]
if ($what -in "tap", "drag", "move", "scroll") {
  Find $args[1]
  $from = Place
  $x = $from.X + [int]$args[2]
  $y = $from.Y + [int]$args[3]
  [void][Win]::SetCursorPos($x, $y)
  Start-Sleep -Milliseconds 100
}
switch ($what) {
  "tap" { Mouse 2; Mouse 4 }
  "scroll" { foreach ($i in 1..[int]$args[4]) { Mouse 0x800 -120 } }
  { $_ -in "drag", "move" } {
    $dx = [int]$args[4] - [int]$args[2]
    $dy = [int]$args[5] - [int]$args[3]
    Mouse 2
    foreach ($i in 1..10) {
      [void][Win]::SetCursorPos($x + $dx * $i / 10, $y + $dy * $i / 10)
      Start-Sleep -Milliseconds 30
    }
    Start-Sleep -Milliseconds 100
    Mouse 4
    $to = Place
    if ($what -eq "move" -and ($to.X -ne $from.X + $dx -or $to.Y -ne $from.Y + $dy)) {
      throw "it went from $($from.X) $($from.Y) to $($to.X) $($to.Y)"
    }
  }
  "type" {
    foreach ($c in $args[1].ToCharArray()) { [Win]::Press(0, $c); Start-Sleep -Milliseconds 30 }
  }
  "key" { [Win]::Press(@{ backspace = 8; done = 13; left = 37 }[$args[1]], [char]0) }
}
