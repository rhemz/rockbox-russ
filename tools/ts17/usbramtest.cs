// usbramtest: drives the TS17's USB RAM test image (TS17_USB_RAMTEST,
// firmware/target/arm/lark/usb-ramtest-lark.c) from Windows.
//
// The image serves a 1 MiB RAM disk labelled TS17RAMTEST instead of the
// card and never writes the card. Each pass: CONTROL.BIN gets the seed,
// the pass number and the mode (which USB OUT DMA variant the player uses
// from then on); DATA.BIN (960 KiB) is written in chunks of random size
// with sectors the player checks as they arrive; then it is read back and
// compared here. At the end STATS.TXT, the player's own account (checked
// sectors, bad ones with the USB transfer that brought each, timing), is
// printed. All file I/O bypasses Windows' cache (FILE_FLAG_NO_BUFFERING,
// write-through), so every byte crosses USB. No administrator rights.
//
// Usage: usbramtest [E:] [--mode M] [--passes N | --minutes M] [--seed S]
//                   [--keep] [--stats]
//   M: a number (0x41) or names joined by '+': out-dma uncached
//      drain-first bytewise single32 reset-each card-load in-uncached
//      in-no-commit; cpu (0, the default) = OUT by the CPU as normal builds
//   --keep: keep the player's counters (default: cleared at the start)
//   --stats: only print STATS.TXT
// Or, on any drive (a normal build's card): usbramtest --file PATH [--mb N]
//   writes a new file of N MiB (default 64) in 1 MiB writes, reads it back
//   and compares, then deletes it: write and read speed with every byte
//   checked. PATH must not exist.
// Exit 0: every sector right both ways; 1: something was wrong; 2: usage
// or I/O failure.
//
// Build: C:\Windows\Microsoft.NET\Framework64\v4.0.30319\csc.exe
//        /platform:x64 /out:usbramtest.exe usbramtest.cs

using System;
using System.ComponentModel;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Runtime.InteropServices;
using System.Text;
using Microsoft.Win32.SafeHandles;

static class Native
{
    public const uint GENERIC_READ = 0x80000000, GENERIC_WRITE = 0x40000000;
    public const uint FILE_SHARE_READ = 1, FILE_SHARE_WRITE = 2, OPEN_EXISTING = 3;
    public const uint FILE_FLAG_NO_BUFFERING = 0x20000000, FILE_FLAG_WRITE_THROUGH = 0x80000000;
    public const uint MEM_COMMIT = 0x1000, MEM_RESERVE = 0x2000, MEM_RELEASE = 0x8000, PAGE_READWRITE = 4;

    [DllImport("kernel32.dll", SetLastError = true, CharSet = CharSet.Unicode)]
    public static extern SafeFileHandle CreateFile(string name, uint access, uint share, IntPtr sa,
        uint disposition, uint flags, IntPtr template);
    [DllImport("kernel32.dll", SetLastError = true)]
    public static extern bool WriteFile(SafeFileHandle h, IntPtr buf, uint n, out uint done, IntPtr ov);
    [DllImport("kernel32.dll", SetLastError = true)]
    public static extern bool ReadFile(SafeFileHandle h, IntPtr buf, uint n, out uint done, IntPtr ov);
    [DllImport("kernel32.dll", SetLastError = true)]
    public static extern bool SetFilePointerEx(SafeFileHandle h, long dist, out long pos, uint method);
    [DllImport("kernel32.dll", SetLastError = true)]
    public static extern IntPtr VirtualAlloc(IntPtr addr, UIntPtr size, uint type, uint protect);
    [DllImport("kernel32.dll", SetLastError = true)]
    public static extern bool VirtualFree(IntPtr addr, UIntPtr size, uint type);
}

static class Program
{
    const int Sector = 512;
    const int DataSectors = 1920;           // DATA.BIN, as usb-ramtest-lark.c
    const int StatsBytes = 16 * Sector;
    const uint CtlMagic = 0x43525354, DataMagic = 0x44525354;
    const uint CtlReset = 1;
    static readonly string[] ModeNames = {
        "out-dma", "uncached", "drain-first", "bytewise", "single32",
        "reset-each", "card-load", "in-uncached", "in-no-commit",
    };
    static readonly int[] Chunks = { 1, 2, 3, 4, 8, 16, 32, 33, 64, 127, 128, 256 };

    static IntPtr buf;                      // page-aligned, as unbuffered I/O wants
    const int BufBytes = 256 * Sector;

    static int Main(string[] args)
    {
        string drive = null;
        uint mode = 0, seed = 0;
        int passes = 1;
        double minutes = 0;
        bool keep = false, statsOnly = false;
        string file = null;
        int mb = 64;
        try {
            for (int i = 0; i < args.Length; i++) {
                string a = args[i];
                if (a == "--file") file = args[++i];
                else if (a == "--mb") mb = int.Parse(args[++i]);
                else if (a == "--mode") mode = ParseMode(args[++i]);
                else if (a == "--passes") passes = int.Parse(args[++i]);
                else if (a == "--minutes") minutes = double.Parse(args[++i], System.Globalization.CultureInfo.InvariantCulture);
                else if (a == "--seed") seed = ParseNumber(args[++i]);
                else if (a == "--keep") keep = true;
                else if (a == "--stats") statsOnly = true;
                else if (a.Length == 2 && a[1] == ':') drive = a.ToUpperInvariant();
                else throw new ArgumentException("unknown argument " + a);
            }
        } catch (Exception e) {
            Console.Error.WriteLine("usbramtest: " + e.Message);
            return 2;
        }

        if (file != null) {
            buf = Native.VirtualAlloc(IntPtr.Zero, (UIntPtr)FileChunk, Native.MEM_COMMIT | Native.MEM_RESERVE, Native.PAGE_READWRITE);
            try {
                return FileTest(file, mb, seed != 0 ? seed : (uint)new Random().Next(1, int.MaxValue));
            } catch (Exception e) {
                Console.Error.WriteLine("usbramtest: " + e.Message);
                return 2;
            } finally {
                Native.VirtualFree(buf, UIntPtr.Zero, Native.MEM_RELEASE);
            }
        }

        drive = drive ?? FindDrive();
        if (drive == null) {
            Console.Error.WriteLine("usbramtest: no drive labelled TS17RAMTEST (is the RAM test image on the player, on its USB screen?)");
            return 2;
        }
        buf = Native.VirtualAlloc(IntPtr.Zero, (UIntPtr)BufBytes, Native.MEM_COMMIT | Native.MEM_RESERVE, Native.PAGE_READWRITE);
        try {
            if (statsOnly) {
                Console.Write(ReadStats(drive));
                return 0;
            }
            if (seed == 0) {
                seed = (uint)new Random().Next(1, int.MaxValue);
            }
            Console.WriteLine("drive {0}, mode 0x{1:x3} ({2}), seed 0x{3:x8}", drive, mode, ModeText(mode), seed);
            long hostBad = 0;
            var clock = Stopwatch.StartNew();
            for (int pass = 1; minutes > 0 ? clock.Elapsed.TotalMinutes < minutes : pass <= passes; pass++) {
                WriteControl(drive, seed, (uint)pass, mode, !keep && pass == 1);
                var rnd = new Random((int)(seed ^ (uint)pass * 2654435761u));
                double wMBs = WriteData(drive, seed, (uint)pass, rnd);
                long bad;
                double rMBs = ReadBack(drive, seed, (uint)pass, rnd, out bad);
                hostBad += bad;
                Console.WriteLine("pass {0}: write {1:F1} MB/s, read {2:F1} MB/s, {3} wrong on read-back", pass, wMBs, rMBs, bad);
            }
            string stats = ReadStats(drive);
            Console.WriteLine();
            Console.Write(stats);
            long playerBad = StatValue(stats, "sectors_bad");
            long checkedCount = StatValue(stats, "sectors_checked");
            long badCbws = StatValue(stats, "bad_cbws");
            Console.WriteLine();
            Console.WriteLine("result: player checked {0} sectors, {1} wrong as they came in; {2} wrong on read-back; {3} bad CBWs",
                checkedCount, playerBad, hostBad, badCbws);
            return playerBad == 0 && hostBad == 0 && badCbws == 0 && checkedCount > 0 ? 0 : 1;
        } catch (Exception e) {
            Console.Error.WriteLine("usbramtest: " + e.Message);
            try { Console.Write(ReadStats(FindDrive() ?? drive)); } catch { }
            return 2;
        } finally {
            Native.VirtualFree(buf, UIntPtr.Zero, Native.MEM_RELEASE);
        }
    }

    static uint ParseNumber(string s)
    {
        return s.StartsWith("0x", StringComparison.OrdinalIgnoreCase)
            ? Convert.ToUInt32(s.Substring(2), 16) : uint.Parse(s);
    }

    static uint ParseMode(string s)
    {
        if (char.IsDigit(s[0])) return ParseNumber(s);
        uint m = 0;
        foreach (string name in s.Split('+', ',')) {
            if (name == "cpu") continue;
            int bit = Array.IndexOf(ModeNames, name);
            if (bit < 0) throw new ArgumentException("unknown mode " + name);
            m |= 1u << bit;
        }
        return m;
    }

    static string ModeText(uint m)
    {
        var names = Enumerable.Range(0, ModeNames.Length).Where(b => (m & (1u << b)) != 0).Select(b => ModeNames[b]);
        string t = string.Join("+", names);
        return t.Length > 0 ? t : "cpu";
    }

    static string FindDrive()
    {
        foreach (var d in DriveInfo.GetDrives()) {
            try {
                if (d.IsReady && d.VolumeLabel == "TS17RAMTEST") return d.Name.Substring(0, 2);
            } catch { }
        }
        return null;
    }

    static SafeFileHandle Open(string path, bool write)
    {
        var h = Native.CreateFile(path, Native.GENERIC_READ | (write ? Native.GENERIC_WRITE : 0),
            Native.FILE_SHARE_READ | Native.FILE_SHARE_WRITE, IntPtr.Zero, Native.OPEN_EXISTING,
            Native.FILE_FLAG_NO_BUFFERING | Native.FILE_FLAG_WRITE_THROUGH, IntPtr.Zero);
        if (h.IsInvalid) throw new Win32Exception(Marshal.GetLastWin32Error(), "open " + path);
        return h;
    }

    static void Seek(SafeFileHandle h, long pos)
    {
        long now;
        if (!Native.SetFilePointerEx(h, pos, out now, 0)) throw new Win32Exception(Marshal.GetLastWin32Error(), "seek");
    }

    static void Write(SafeFileHandle h, int bytes)
    {
        uint done;
        if (!Native.WriteFile(h, buf, (uint)bytes, out done, IntPtr.Zero) || done != bytes)
            throw new Win32Exception(Marshal.GetLastWin32Error(), "write");
    }

    static void Read(SafeFileHandle h, int bytes)
    {
        uint done;
        if (!Native.ReadFile(h, buf, (uint)bytes, out done, IntPtr.Zero) || done != bytes)
            throw new Win32Exception(Marshal.GetLastWin32Error(), "read");
    }

    static void PutWords(int offset, uint[] w)
    {
        var bytes = new byte[w.Length * 4];
        Buffer.BlockCopy(w, 0, bytes, 0, bytes.Length);
        Marshal.Copy(bytes, 0, buf + offset, bytes.Length);
    }

    static void WriteControl(string drive, uint seed, uint pass, uint mode, bool reset)
    {
        var w = new uint[Sector / 4];
        w[0] = CtlMagic; w[1] = seed; w[2] = pass; w[3] = mode; w[4] = reset ? CtlReset : 0;
        PutWords(0, w);
        using (var h = Open(drive + "\\CONTROL.BIN", true)) Write(h, Sector);
    }

    // DATA.BIN sector IDX of a pass, as usb-ramtest-lark.c checks it
    static uint[] Pattern(uint seed, uint pass, uint idx)
    {
        var w = new uint[Sector / 4];
        w[0] = DataMagic; w[1] = seed; w[2] = idx; w[3] = pass;
        uint x = seed ^ unchecked(idx * 0x9e3779b1u) ^ unchecked(pass * 0x85ebca77u);
        if (x == 0) x = 1;
        for (int i = 4; i < w.Length; i++) {
            x ^= x << 13; x ^= x >> 17; x ^= x << 5;
            w[i] = x;
        }
        return w;
    }

    static double WriteData(string drive, uint seed, uint pass, Random rnd)
    {
        var sw = new Stopwatch();
        using (var h = Open(drive + "\\DATA.BIN", true)) {
            for (int s = 0; s < DataSectors; ) {
                int n = Math.Min(Chunks[rnd.Next(Chunks.Length)], DataSectors - s);
                for (int k = 0; k < n; k++) PutWords(k * Sector, Pattern(seed, pass, (uint)(s + k)));
                Seek(h, (long)s * Sector);
                sw.Start();
                Write(h, n * Sector);
                sw.Stop();
                s += n;
            }
        }
        return DataSectors * (double)Sector / sw.Elapsed.TotalSeconds / 1e6;
    }

    static double ReadBack(string drive, uint seed, uint pass, Random rnd, out long bad)
    {
        var sw = new Stopwatch();
        var got = new byte[Sector];
        var want = new byte[Sector];
        bad = 0;
        using (var h = Open(drive + "\\DATA.BIN", false)) {
            for (int s = 0; s < DataSectors; ) {
                int n = Math.Min(Chunks[rnd.Next(Chunks.Length)], DataSectors - s);
                Seek(h, (long)s * Sector);
                sw.Start();
                Read(h, n * Sector);
                sw.Stop();
                for (int k = 0; k < n; k++) {
                    Marshal.Copy(buf + k * Sector, got, 0, Sector);
                    Buffer.BlockCopy(Pattern(seed, pass, (uint)(s + k)), 0, want, 0, Sector);
                    if (!got.SequenceEqual(want)) {
                        if (bad < 10) Report(s + k, got, want);
                        bad++;
                    }
                }
                s += n;
            }
        }
        return DataSectors * (double)Sector / sw.Elapsed.TotalSeconds / 1e6;
    }

    static void Report(int idx, byte[] got, byte[] want)
    {
        int at = 0;
        while (at < Sector && got[at] == want[at]) at++;
        at &= ~3;
        Console.WriteLine("  read-back: DATA.BIN sector {0}: found {1:x8} {2:x8} index {3} pass {4}; first bad byte {5}: {6:x8}, want {7:x8}",
            idx, BitConverter.ToUInt32(got, 0), BitConverter.ToUInt32(got, 4), BitConverter.ToUInt32(got, 8),
            BitConverter.ToUInt32(got, 12), at, BitConverter.ToUInt32(got, at), BitConverter.ToUInt32(want, at));
    }

    static string ReadStats(string drive)
    {
        var text = new byte[StatsBytes];
        using (var h = Open(drive + "\\STATS.TXT", false)) Read(h, StatsBytes);
        Marshal.Copy(buf, text, 0, StatsBytes);
        string s = Encoding.ASCII.GetString(text).TrimEnd(' ', '\r', '\n');
        return s + "\r\n";
    }

    const int FileChunk = 1 << 20;

    // A new file of MB MiB: written in 1 MiB unbuffered writes, read back,
    // compared (the same sector pattern, pass 1), deleted
    static int FileTest(string path, int mb, uint seed)
    {
        if (File.Exists(path)) {
            Console.Error.WriteLine("usbramtest: {0} exists; give a new name", path);
            return 2;
        }
        int perChunk = FileChunk / Sector;
        long bad = 0;
        var w = new Stopwatch();
        var r = new Stopwatch();
        var got = new byte[Sector];
        var want = new byte[Sector];
        try {
            using (var fs = new FileStream(path, FileMode.CreateNew)) fs.SetLength((long)mb * FileChunk);
            using (var h = Open(path, true)) {
                for (int c = 0; c < mb; c++) {
                    for (int k = 0; k < perChunk; k++) PutWords(k * Sector, Pattern(seed, 1, (uint)(c * perChunk + k)));
                    w.Start();
                    Write(h, FileChunk);
                    w.Stop();
                }
            }
            using (var h = Open(path, false)) {
                for (int c = 0; c < mb; c++) {
                    r.Start();
                    Read(h, FileChunk);
                    r.Stop();
                    for (int k = 0; k < perChunk; k++) {
                        int idx = c * perChunk + k;
                        Marshal.Copy(buf + k * Sector, got, 0, Sector);
                        Buffer.BlockCopy(Pattern(seed, 1, (uint)idx), 0, want, 0, Sector);
                        if (!got.SequenceEqual(want)) {
                            if (bad < 10) Report(idx, got, want);
                            bad++;
                        }
                    }
                }
            }
        } finally {
            if (File.Exists(path)) File.Delete(path);
        }
        double bytes = (double)mb * FileChunk;
        Console.WriteLine("{0}: {1} MiB, write {2:F1} MB/s, read {3:F1} MB/s, {4} sectors wrong on read-back",
            path, mb, bytes / w.Elapsed.TotalSeconds / 1e6, bytes / r.Elapsed.TotalSeconds / 1e6, bad);
        return bad == 0 ? 0 : 1;
    }

    static long StatValue(string stats, string key)
    {
        string[] t = stats.Split(new[] { ' ', '\r', '\n', ';' }, StringSplitOptions.RemoveEmptyEntries);
        int i = Array.IndexOf(t, key);
        long v;
        return i >= 0 && i + 1 < t.Length && long.TryParse(t[i + 1], out v) ? v : -1;
    }
}
