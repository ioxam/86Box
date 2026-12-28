# Windows test PC: setup

Do the steps in this order. Copy one command at a time.
No Ubuntu on WSL is needed. WSL can stay installed.

## Who does what

- You do every step here yourself. Everything that needs administrator
  rights stays with you, now and later.
- Claude gets a separate Windows account named "Bench" with NO
  administrator rights. It logs in from the test Mac over SSH, reads the
  tools in `V:\msys64` and writes only in `V:\Bench`.
- If something needs installing later, Claude gives you the command and
  you decide.
- Debugging, builds and speed tests need no administrator. For some
  profiling Windows asks for one: then Claude gives you two commands
  (start and stop the recording) and reads only the file it saves.

## Step 1: Look at the disks (changes nothing)

Open PowerShell AS ADMINISTRATOR (right-click Start, "Terminal (Admin)").

```powershell
Get-PhysicalDisk | Sort-Object DeviceId | Format-Table DeviceId, FriendlyName, MediaType, BusType, @{n='GB';e={[math]::Round($_.Size/1GB)}}
```

```powershell
Get-Volume | Format-Table DriveLetter, FileSystemLabel, FileSystem, @{n='GB';e={[math]::Round($_.Size/1GB)}}, @{n='FreeGB';e={[math]::Round($_.SizeRemaining/1GB)}}
```

```powershell
(Get-CimInstance Win32_OperatingSystem).Caption; [Environment]::OSVersion.Version.Build
```

Choose ONE disk that is not the Windows disk. NVMe is best, otherwise
any SSD. No striping. Make sure it holds nothing you need.
Not sure which one is empty? Stop here and ask.

## Step 2: Prepare the disk

> **THIS ERASES THE CHOSEN DISK. Check its name and size twice.**

Everything is done in Windows Settings. The disk must be UNALLOCATED:
do not format it first. The Dev Drive is made directly from the empty
space.

1. Open Settings > System > Storage > Advanced storage settings
   > Disks & volumes.
2. Find the chosen disk.
   - If it has volumes: open the Properties of each, choose Delete,
     until the whole disk shows as "Unallocated".
   - If it is brand new: Windows asks to initialize it. Choose GPT.
3. Make the Dev Drive. Click "Create dev drive", then "Unallocated
   space" (or, next to the unallocated space: "Create volume" >
   "Create Dev Drive"). Check that it is the chosen disk:
   - Label: `Bench`
   - Letter: `V`
   - Size: the whole disk

If V is taken, use another free letter, also in the commands below.

No "Create dev drive" button? Run Windows Update, restart, look again.

Check, in PowerShell as administrator:

```powershell
fsutil devdrv query V:
```

It should say that V: is a trusted developer volume.

## Step 3: Build tools (MSYS2)

You install these with your own account.

1. Download the installer from https://www.msys2.org and run it.
2. Installation folder: `V:\msys64`
3. Open "MSYS2 UCRT64" from the Start menu (not "MSYS2 MSYS").
4. Run this. If the window closes, open it again and run it once more:

```bash
pacman -Syu
```

5. Then this (one long line, press Enter to accept):

```bash
pacman -S --needed git rsync mingw-w64-ucrt-x86_64-{ninja,cmake,gcc,pkgconf,freetype,sdl3,zlib,libpng,openal,rtmidi,libslirp,fluidsynth,libserialport,libsndfile,qt6-static,libwebp,libtiff,qt6-base,qt6-tools,qt6-translations,vulkan-headers,llvm-openmp,zstd,libarchive,libiconv,python}
```

6. Check (each should print a version):

```bash
gcc --version; cmake --version; git --version
```

## Step 4: The account "Bench" (no administrator)

Create the account by hand, signed in with your own account:

1. Open Settings > Accounts > Other users.
2. Click "Add account".
3. Choose "I don't have this person's sign-in information", then
   "Add a user without a Microsoft account".
4. Name: `Bench`. Password: one of your own, do not send it to anyone.
   Windows also asks for three security questions: answer anything.
5. The list must now show "Bench", "Local account" and NOT
   "Administrator". If it says Administrator: open it, "Change account
   type", choose "Standard User".

Do not use your own account for this: SSH would then reach
your personal files, and get administrator rights if it has them.

The rest is typed in PowerShell as administrator, one by one.

So that the password does not run out after some weeks:

```powershell
Set-LocalUser -Name Bench -PasswordNeverExpires $true
```

Check that it is NOT an administrator. "Bench" must not be in this list:

```powershell
Get-LocalGroupMember -SID S-1-5-32-544
```

Its own folder, the only place on V: where it may write:

```powershell
New-Item -ItemType Directory V:\Bench
```

```powershell
icacls V:\ /remove:g "*S-1-5-11"
```

```powershell
icacls V:\Bench /grant "Bench:(OI)(CI)M"
```

It can read the tools in `V:\msys64` but not change them. From now on YOU
also need administrator rights to change them.
To install or update tools later, start "MSYS2 UCRT64" with a
right-click, "Run as administrator".

### Your other drives

Windows normally lets every account read and write extra drives
(D:, E:, ...). To keep Bench out, run this for each other drive,
with its letter. It can take a while on a full drive:

```powershell
icacls D:\ /deny "Bench:(OI)(CI)F"
```

Do NOT do this for C: or V:. On C: Windows already protects its own
files and the personal folders of other accounts.
To take it back: `icacls D:\ /remove:d Bench`

Then sign in to Windows once as "Bench" (Start > your picture > switch
account), wait for the desktop, sign out, and go back to your account.

## Step 5: SSH, only for "Bench"

In PowerShell as administrator, one by one:

```powershell
Add-WindowsCapability -Online -Name OpenSSH.Server~~~~0.0.1.0
```

```powershell
Start-Service sshd; Set-Service sshd -StartupType Automatic
```

The public key of the test Mac, in a file that only administrators can change.
Replace `PUT THE PUBLIC KEY HERE` by the content of the `.pub` file from
`~/.ssh` on that Mac (one line, starts with ssh-ed25519):

```powershell
Set-Content -Encoding ascii -Path C:\ProgramData\ssh\Bench_authorized_keys -Value 'PUT THE PUBLIC KEY HERE'
```

```powershell
icacls C:\ProgramData\ssh\Bench_authorized_keys /inheritance:r /grant "*S-1-5-32-544:F" /grant "*S-1-5-18:F"
```

Allow only Bench, and only with the key (no passwords). In the two lines
with `AllowUsers` and `Match User` the name stays in SMALL letters: Windows'
SSH server asks for that, whatever the account is called. Keep a copy of
the settings first:

```powershell
Copy-Item C:\ProgramData\ssh\sshd_config C:\ProgramData\ssh\sshd_config.before
```

```powershell
$old = Get-Content C:\ProgramData\ssh\sshd_config.before
```

```powershell
$top = 'AllowUsers bench','PasswordAuthentication no'
```

```powershell
$end = 'Match User bench','    AuthorizedKeysFile __PROGRAMDATA__/ssh/Bench_authorized_keys'
```

```powershell
Set-Content -Encoding ascii -Path C:\ProgramData\ssh\sshd_config -Value ($top + $old + $end)
```

Check the settings (it should print nothing), then start with them:

```powershell
& C:\Windows\System32\OpenSSH\sshd.exe -t
```

```powershell
Restart-Service sshd
```

Accept connections from your home network only:

```powershell
Set-NetFirewallRule -Name OpenSSH-Server-In-TCP -RemoteAddress LocalSubnet
```

Check that it runs (it should say "Running"):

```powershell
Get-Service sshd
```

### To switch it off at any time

```powershell
Stop-Service sshd; Set-Service sshd -StartupType Disabled
```

## Step 6: Windows settings

- Sleep: off while we test (Settings > System > Power).
- Network: "Private" (Settings > Network & internet > your connection).
- Do not open any port on the router.

### Sign in to "Bench" by itself at every start

86Box may need a real desktop to open its window. SSH alone works
without this.

1. From your own account, download Autologon from Microsoft:
   https://learn.microsoft.com/sysinternals/downloads/autologon
2. Unpack it, right-click Autologon64.exe > "Run as administrator".
3. Fill in:
   - Username: `Bench`
   - Domain: the name of this PC (command: `hostname`)
   - Password: the one you gave to Bench. Type it with care, the tool
     does not check it.
4. Click "Enable", then restart. The Bench desktop should appear.

To get to your own account: Start > the picture > switch account.
Hold Shift during the start to skip it once.
To switch it off: start the tool again and click "Disable".

Good to know: whoever switches the PC on lands in Bench. Windows keeps
the password encrypted, but an administrator of this PC can read it, so
use one that you use nowhere else.

## Step 7: What the test Mac needs to know

1. The IP address of this PC (command: `ipconfig`)
2. The drive letter, if it is not V:
3. Any step that gave an error, with its text

Never a password.
