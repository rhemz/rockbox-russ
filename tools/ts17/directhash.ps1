# directhash.ps1 LISTFILE : SHA-256 of each file named in LISTFILE (one path
# a line), read from the device itself, past Windows' file cache
# (FILE_FLAG_NO_BUFFERING). Prints "<sha256>  <path>" a line, or
# "ERROR <code>  <path>".
#
# Why: a read-back straight after a copy is served from the cache, so it
# matches whatever the card really holds. cardverify.js uses this to check a
# card copy against its source.
param([Parameter(Mandatory=$true)][string]$ListFile)
Add-Type -TypeDefinition @'
using System;
using System.IO;
using System.Runtime.InteropServices;
using System.Security.Cryptography;
using Microsoft.Win32.SafeHandles;
public static class DirectHash {
    [DllImport("kernel32.dll", SetLastError = true, CharSet = CharSet.Unicode)]
    static extern SafeFileHandle CreateFileW(string name, uint access, uint share,
        IntPtr sec, uint disposition, uint flags, IntPtr template);
    [DllImport("kernel32.dll", SetLastError = true)]
    static extern bool ReadFile(SafeFileHandle h, IntPtr buf, uint len, out uint read, IntPtr ov);
    [DllImport("kernel32.dll", SetLastError = true)]
    static extern IntPtr VirtualAlloc(IntPtr addr, UIntPtr size, uint type, uint protect);
    const int CHUNK = 1 << 20;
    static IntPtr page = VirtualAlloc(IntPtr.Zero, (UIntPtr)CHUNK, 0x3000, 4); // page-aligned
    static byte[] managed = new byte[CHUNK];
    public static string Hash(string path) {
        // GENERIC_READ, share read|write, OPEN_EXISTING, NO_BUFFERING|SEQUENTIAL_SCAN
        using (SafeFileHandle h = CreateFileW(path, 0x80000000, 3, IntPtr.Zero, 3, 0x20000000 | 0x08000000, IntPtr.Zero)) {
            if (h.IsInvalid) return "ERROR " + Marshal.GetLastWin32Error();
            using (SHA256 sha = SHA256.Create()) {
                uint n;
                for (;;) {
                    if (!ReadFile(h, page, CHUNK, out n, IntPtr.Zero)) return "ERROR " + Marshal.GetLastWin32Error();
                    if (n == 0) break;
                    Marshal.Copy(page, managed, 0, (int)n);
                    sha.TransformBlock(managed, 0, (int)n, null, 0);
                }
                sha.TransformFinalBlock(managed, 0, 0);
                return BitConverter.ToString(sha.Hash).Replace("-", "").ToLowerInvariant();
            }
        }
    }
}
'@
foreach ($p in [System.IO.File]::ReadAllLines($ListFile)) {
    if ($p) { [Console]::Out.WriteLine(([DirectHash]::Hash($p)) + "  " + $p) }
}
