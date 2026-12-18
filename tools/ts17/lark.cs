// lark: a Windows host tool for the TS17 (Actions Lark 0x2351) in its boot
// ROM's ADFU download mode (USB 10d6:10d6), over Windows' built-in WinUSB.
//
// Protocol and payloads follow earlier GPL-2.0-or-later host tools for this
// player:
//   - bulk-only framing (CBW/data/CSW), tag 0, vendor CDB 0xCD
//     <cmd:u32 len:u32 addr:u32>: 0x93 read RAM, 0x13 write RAM, 0x20 switch
//   - hook.bin (resident stub the ROM's USB loop calls) and ops.bin (a
//     register-script gadget with a fault table), sources in
//     payloads-src/, run in RAM only.
// Commands that only read: list, ident, probe, peek, r32, dump.
// Commands that change state: kick (stock -> download mode), guard (charger
// CV/stop bits, as the earlier tools do on every probe), boot (watchdog reset into
// whatever is flashed). Nothing here erases or programs flash.
//
// Build: csc /platform:x64 /out:lark.exe lark.cs   (.NET Framework 4.x)

using System;
using System.Collections.Generic;
using System.ComponentModel;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Runtime.InteropServices;
using System.Security.Cryptography;
using System.Text;
using System.Threading;
using Microsoft.Win32;
using Microsoft.Win32.SafeHandles;

static class Native
{
    public const uint DIGCF_PRESENT = 0x02, DIGCF_DEVICEINTERFACE = 0x10;
    public const uint GENERIC_READ = 0x80000000, GENERIC_WRITE = 0x40000000;
    public const uint FILE_SHARE_READ = 1, FILE_SHARE_WRITE = 2, OPEN_EXISTING = 3;
    public const uint FILE_ATTRIBUTE_NORMAL = 0x80, FILE_FLAG_OVERLAPPED = 0x40000000;
    public const uint PIPE_TRANSFER_TIMEOUT = 0x03;

    [StructLayout(LayoutKind.Sequential)]
    public struct SP_DEVICE_INTERFACE_DATA { public uint cbSize; public Guid InterfaceClassGuid; public uint Flags; public IntPtr Reserved; }

    [StructLayout(LayoutKind.Sequential, Pack = 1)]
    public struct USB_INTERFACE_DESCRIPTOR
    {
        public byte bLength, bDescriptorType, bInterfaceNumber, bAlternateSetting, bNumEndpoints,
            bInterfaceClass, bInterfaceSubClass, bInterfaceProtocol, iInterface;
    }

    [StructLayout(LayoutKind.Sequential)]
    public struct WINUSB_PIPE_INFORMATION { public int PipeType; public byte PipeId; public ushort MaximumPacketSize; public byte Interval; }

    [DllImport("setupapi.dll", SetLastError = true)]
    public static extern IntPtr SetupDiGetClassDevs(ref Guid g, IntPtr enumerator, IntPtr parent, uint flags);
    [DllImport("setupapi.dll", SetLastError = true)]
    public static extern bool SetupDiEnumDeviceInterfaces(IntPtr set, IntPtr devInfo, ref Guid g, uint index, ref SP_DEVICE_INTERFACE_DATA data);
    [DllImport("setupapi.dll", SetLastError = true, CharSet = CharSet.Unicode)]
    public static extern bool SetupDiGetDeviceInterfaceDetail(IntPtr set, ref SP_DEVICE_INTERFACE_DATA data, IntPtr detail, uint size, out uint required, IntPtr devInfo);
    [DllImport("setupapi.dll", SetLastError = true)]
    public static extern bool SetupDiDestroyDeviceInfoList(IntPtr set);
    [DllImport("kernel32.dll", SetLastError = true, CharSet = CharSet.Unicode)]
    public static extern SafeFileHandle CreateFile(string name, uint access, uint share, IntPtr sa, uint disp, uint flags, IntPtr tmpl);
    [DllImport("winusb.dll", SetLastError = true)]
    public static extern bool WinUsb_Initialize(SafeFileHandle dev, out IntPtr h);
    [DllImport("winusb.dll", SetLastError = true)]
    public static extern bool WinUsb_Free(IntPtr h);
    [DllImport("winusb.dll", SetLastError = true)]
    public static extern bool WinUsb_QueryInterfaceSettings(IntPtr h, byte alt, out USB_INTERFACE_DESCRIPTOR d);
    [DllImport("winusb.dll", SetLastError = true)]
    public static extern bool WinUsb_QueryPipe(IntPtr h, byte alt, byte index, out WINUSB_PIPE_INFORMATION p);
    [DllImport("winusb.dll", SetLastError = true)]
    public static extern bool WinUsb_SetPipePolicy(IntPtr h, byte pipe, uint type, uint len, ref uint value);
    [DllImport("winusb.dll", SetLastError = true)]
    public static extern bool WinUsb_ReadPipe(IntPtr h, byte pipe, byte[] buf, uint len, out uint done, IntPtr ov);
    [DllImport("winusb.dll", SetLastError = true)]
    public static extern bool WinUsb_WritePipe(IntPtr h, byte pipe, byte[] buf, uint len, out uint done, IntPtr ov);
    [DllImport("winusb.dll", SetLastError = true)]
    public static extern bool WinUsb_FlushPipe(IntPtr h, byte pipe);
}

class LarkError : Exception { public LarkError(string m) : base(m) { } }

// Raw bulk pipes to interface 0 of a WinUSB-bound device. Reads are a byte
// stream: one bulk read can hold a data phase and the CSW behind it.
class Link : IDisposable
{
    static readonly Guid UsbDevice = new Guid("A5DCBF10-6530-11D2-901F-00C04FB951ED");
    SafeFileHandle file;
    IntPtr h;
    public byte EpIn, EpOut;
    byte[] pending = new byte[0];
    uint inTimeout = 0;

    public static List<string> Paths(ushort vid, ushort pid)
    {
        var guids = new List<Guid>();
        string key = string.Format(@"SYSTEM\CurrentControlSet\Enum\USB\VID_{0:X4}&PID_{1:X4}", vid, pid);
        using (var k = Registry.LocalMachine.OpenSubKey(key))
        {
            if (k != null)
                foreach (var inst in k.GetSubKeyNames())
                    using (var p = k.OpenSubKey(inst + @"\Device Parameters"))
                    {
                        if (p == null) continue;
                        var multi = p.GetValue("DeviceInterfaceGUIDs") as string[];
                        var single = p.GetValue("DeviceInterfaceGUID") as string;
                        if (multi != null) foreach (var s in multi) { Guid g; if (Guid.TryParse(s, out g)) guids.Add(g); }
                        if (single != null) { Guid g; if (Guid.TryParse(single, out g)) guids.Add(g); }
                    }
        }
        guids.Add(UsbDevice);
        string tag = string.Format("vid_{0:x4}&pid_{1:x4}", vid, pid);
        var found = new List<string>();
        foreach (var g0 in guids.Distinct())
        {
            Guid g = g0;
            IntPtr set = Native.SetupDiGetClassDevs(ref g, IntPtr.Zero, IntPtr.Zero, Native.DIGCF_PRESENT | Native.DIGCF_DEVICEINTERFACE);
            if (set == new IntPtr(-1)) continue;
            try
            {
                for (uint i = 0; ; i++)
                {
                    var d = new Native.SP_DEVICE_INTERFACE_DATA();
                    d.cbSize = (uint)Marshal.SizeOf(d);
                    if (!Native.SetupDiEnumDeviceInterfaces(set, IntPtr.Zero, ref g, i, ref d)) break;
                    uint need;
                    Native.SetupDiGetDeviceInterfaceDetail(set, ref d, IntPtr.Zero, 0, out need, IntPtr.Zero);
                    IntPtr buf = Marshal.AllocHGlobal((int)need + 8);
                    try
                    {
                        Marshal.WriteInt32(buf, IntPtr.Size == 8 ? 8 : 6);
                        if (Native.SetupDiGetDeviceInterfaceDetail(set, ref d, buf, need, out need, IntPtr.Zero))
                        {
                            string path = Marshal.PtrToStringUni(new IntPtr(buf.ToInt64() + 4));
                            if (path.ToLowerInvariant().Contains(tag) && !found.Contains(path)) found.Add(path);
                        }
                    }
                    finally { Marshal.FreeHGlobal(buf); }
                }
            }
            finally { Native.SetupDiDestroyDeviceInfoList(set); }
        }
        return found;
    }

    public static bool Present(ushort vid, ushort pid) { return Paths(vid, pid).Count > 0; }

    public Link(ushort vid, ushort pid, double waitS)
    {
        var deadline = DateTime.UtcNow.AddSeconds(waitS);
        List<string> paths = Paths(vid, pid);
        while (paths.Count == 0 && DateTime.UtcNow < deadline) { Thread.Sleep(200); paths = Paths(vid, pid); }
        if (paths.Count == 0) throw new LarkError(string.Format("{0:x4}:{1:x4} is not connected", vid, pid));
        string why = "";
        foreach (var path in paths)
        {
            file = Native.CreateFile(path, Native.GENERIC_READ | Native.GENERIC_WRITE, Native.FILE_SHARE_READ | Native.FILE_SHARE_WRITE,
                IntPtr.Zero, Native.OPEN_EXISTING, Native.FILE_ATTRIBUTE_NORMAL | Native.FILE_FLAG_OVERLAPPED, IntPtr.Zero);
            if (file.IsInvalid) { why = new Win32Exception(Marshal.GetLastWin32Error()).Message; continue; }
            if (!Native.WinUsb_Initialize(file, out h)) { why = new Win32Exception(Marshal.GetLastWin32Error()).Message; file.Dispose(); continue; }
            FindEndpoints();
            return;
        }
        throw new LarkError(string.Format("cannot open {0:x4}:{1:x4} through WinUSB: {2}", vid, pid, why));
    }

    void FindEndpoints()
    {
        Native.USB_INTERFACE_DESCRIPTOR d;
        if (!Native.WinUsb_QueryInterfaceSettings(h, 0, out d)) throw new LarkError("cannot query the interface");
        for (byte i = 0; i < d.bNumEndpoints; i++)
        {
            Native.WINUSB_PIPE_INFORMATION p;
            if (!Native.WinUsb_QueryPipe(h, 0, i, out p)) continue;
            if (p.PipeType != 2) continue; // bulk
            if ((p.PipeId & 0x80) != 0) EpIn = p.PipeId; else EpOut = p.PipeId;
        }
        if (EpIn == 0 || EpOut == 0) throw new LarkError("no bulk endpoint pair");
        uint t = 2000;
        Native.WinUsb_SetPipePolicy(h, EpOut, Native.PIPE_TRANSFER_TIMEOUT, 4, ref t);
        SetInTimeout(1000);
    }

    void SetInTimeout(uint ms)
    {
        if (ms == inTimeout) return;
        Native.WinUsb_SetPipePolicy(h, EpIn, Native.PIPE_TRANSFER_TIMEOUT, 4, ref ms);
        inTimeout = ms;
    }

    public void Drain()
    {
        SetInTimeout(50);
        var buf = new byte[4096];
        uint n;
        for (int i = 0; i < 64; i++)
            if (!Native.WinUsb_ReadPipe(h, EpIn, buf, (uint)buf.Length, out n, IntPtr.Zero) || n == 0) break;
        pending = new byte[0];
        SetInTimeout(1000);
    }

    public void Send(byte[] data)
    {
        uint n;
        if (!Native.WinUsb_WritePipe(h, EpOut, data, (uint)data.Length, out n, IntPtr.Zero))
            throw new LarkError("send: " + new Win32Exception(Marshal.GetLastWin32Error()).Message);
        if (n != data.Length) throw new LarkError(string.Format("short send: {0} of {1}", n, data.Length));
    }

    public byte[] Recv(int n, TimeSpan patience)
    {
        var deadline = DateTime.UtcNow + patience;
        var buf = new byte[4096];
        while (pending.Length < n)
        {
            uint got;
            if (!Native.WinUsb_ReadPipe(h, EpIn, buf, (uint)buf.Length, out got, IntPtr.Zero))
            {
                int e = Marshal.GetLastWin32Error();
                if (e == 121 && DateTime.UtcNow < deadline) continue; // ERROR_SEM_TIMEOUT
                throw new LarkError("recv: " + new Win32Exception(e).Message);
            }
            if (got == 0) continue;
            var nb = new byte[pending.Length + got];
            Buffer.BlockCopy(pending, 0, nb, 0, pending.Length);
            Buffer.BlockCopy(buf, 0, nb, pending.Length, (int)got);
            pending = nb;
        }
        var outb = pending.Take(n).ToArray();
        pending = pending.Skip(n).ToArray();
        return outb;
    }

    // One bulk-only command: CBW (tag 0), optional data, CSW. Returns IN data.
    public byte[] Exec(byte[] cdb, byte cdbLen, int inLen, byte[] outData, TimeSpan patience, bool wantCsw = true)
    {
        var cbw = new byte[31];
        BitConverter.GetBytes(0x43425355u).CopyTo(cbw, 0);
        uint len = (uint)(outData != null ? outData.Length : inLen);
        BitConverter.GetBytes(len).CopyTo(cbw, 8);
        cbw[12] = (byte)(inLen > 0 ? 0x80 : 0);
        cbw[14] = cdbLen;
        Array.Copy(cdb, 0, cbw, 15, Math.Min(16, cdb.Length));
        Send(cbw);
        if (outData != null) Send(outData);
        byte[] data = inLen > 0 ? Recv(inLen, patience) : new byte[0];
        if (!wantCsw) return data;
        var csw = Recv(13, patience);
        uint sig = BitConverter.ToUInt32(csw, 0), tag = BitConverter.ToUInt32(csw, 4), residue = BitConverter.ToUInt32(csw, 8);
        if (sig != 0x53425355 || tag != 0) throw new LarkError(string.Format("bad CSW: sig {0:x8} tag {1:x}", sig, tag));
        if (csw[12] != 0) throw new LarkError(string.Format("device status {0} (residue {1})", csw[12], residue));
        return data;
    }

    public void Dispose()
    {
        if (h != IntPtr.Zero) { Native.WinUsb_Free(h); h = IntPtr.Zero; }
        if (file != null) file.Dispose();
    }
}

class Ops
{
    public const uint W32 = 1, R32 = 2, POLL = 5, DELAY = 6, RMW = 7, COPY = 10, CALL = 11;
    public List<uint[]> List = new List<uint[]>();
    public List<uint[]> Calls = new List<uint[]>();
    Ops Add(uint k, uint a, uint v, uint m) { List.Add(new[] { k, a, v, m }); return this; }
    public Ops W(uint a, uint v) { return Add(W32, a, v, 0); }
    public Ops R(uint a) { return Add(R32, a, 0, 0); }
    public Ops Poll(uint a, uint mask, uint val) { return Add(POLL, a, val, mask); }
    public Ops Delay(uint n) { return Add(DELAY, 0, n, 0); }
    public Ops Rmw(uint a, uint mask, uint val) { return Add(RMW, a, val, mask); }
    public Ops Copy(uint src, uint dst, uint bytes) { return Add(COPY, src, dst, bytes / 4); }
    public Ops Call(uint f, uint[] args) { uint slot = Lark.CALL_ARGS + 16 * (uint)Calls.Count; Calls.Add(args); return Add(CALL, f, slot, 0); }
    public Ops Invalidate() { return W(Lark.CACHE_INV, 1).Poll(Lark.CACHE_INV, 1, 0); }
}

class Lark : IDisposable
{
    public const ushort VID = 0x10d6, PID_ADFU = 0x10d6, PID_STOCK = 0xb00b;
    const uint CMD_READ = 0x93, CMD_WRITE = 0x13, CMD_SWITCH = 0x20;
    const int ROM_BLOCK = 0x200;
    public const uint HOOK_CODE = 0x010199c0, HOOK_CTL = 0x01019980, HOOK_ARM = 0xa4a4c0de, HOOK_DONE = 0xd0d0d0d0;
    public const uint GADGET_CODE = 0x01018000, GADGET_ARGS = 0x01018800, GADGET_BUF = 0x01040000;
    public const uint CALL_ARGS = 0x01019c00, FAULT_TABLE = 0x0101a000, COPY_BUF = 0x01048000, CHUNK = 0x8000;
    public const uint NOR_CTL = 0x40028000, CACHE_CTL = 0x40014000, CACHE_INV = 0x40014004;
    public const uint REMAP2 = 0x40010310, WINDOW = 0x12000000, RANDOMIZER = 0x20001000;
    public const uint WDT_CTL = 0x4000c020, BOOT_MODE = 0x4000c03c;
    public const uint CHG_CTL = 0x40004100, CHG_STOP = 1u << 19, CHG_CV_MASK = 0x1fu << 5;
    public const uint ADC_PEND = 0x40004208, BAT_ADC = 0x40004214, CHARGE_STOP_MV = 4000;
    public const uint FLASH_SIZE = 0x400000;

    Link link;
    static readonly TimeSpan T2 = TimeSpan.FromSeconds(2);

    public Lark(double waitS) { link = new Link(VID, PID_ADFU, waitS); link.Drain(); }
    public void Dispose() { link.Dispose(); }

    static byte[] Cdb(uint cmd, uint len, uint addr)
    {
        var c = new byte[16];
        c[0] = 0xcd;
        BitConverter.GetBytes(cmd).CopyTo(c, 1);
        BitConverter.GetBytes(len).CopyTo(c, 5);
        BitConverter.GetBytes(addr).CopyTo(c, 9);
        return c;
    }

    public ushort Identify()
    {
        var c = new byte[16];
        c[0] = 0xcc; c[7] = 0x12;
        var d = link.Exec(c, 16, 0x12, null, T2);
        if (Encoding.ASCII.GetString(d, 0, 7) != "\0CADFUD") throw new LarkError("not an Actions ADFU ROM");
        return (ushort)(d[7] << 8 | d[8]);
    }

    public byte[] Read(uint addr, int n, TimeSpan patience)
    {
        var outb = new byte[n];
        for (int off = 0; off < n; off += ROM_BLOCK)
        {
            int k = Math.Min(ROM_BLOCK, n - off);
            var d = link.Exec(Cdb(CMD_READ, (uint)k, addr + (uint)off), 16, k, null, patience);
            Buffer.BlockCopy(d, 0, outb, off, k);
        }
        return outb;
    }
    public byte[] Read(uint addr, int n) { return Read(addr, n, T2); }

    public void Write(uint addr, byte[] data)
    {
        for (int off = 0; off < data.Length; off += ROM_BLOCK)
        {
            int k = Math.Min(ROM_BLOCK, data.Length - off);
            var chunk = new byte[k];
            Buffer.BlockCopy(data, off, chunk, 0, k);
            link.Exec(Cdb(CMD_WRITE, (uint)k, addr + (uint)off), 16, 0, chunk, T2);
        }
    }

    void Switch(uint addr)
    {
        try { link.Exec(Cdb(CMD_SWITCH, 0, addr), 16, 0, null, TimeSpan.FromMilliseconds(1500)); }
        catch (LarkError) { link.Drain(); } // the ROM may not send a CSW; the hook works either way
    }

    static byte[] Words(params uint[] w) { var b = new byte[w.Length * 4]; for (int i = 0; i < w.Length; i++) BitConverter.GetBytes(w[i]).CopyTo(b, i * 4); return b; }
    static uint U32(byte[] b, int o) { return BitConverter.ToUInt32(b, o); }

    public uint Install(byte[] hook, byte[] ops)
    {
        if (!Read(HOOK_CODE, hook.Length).SequenceEqual(hook))
        {
            Write(HOOK_CTL, new byte[12]);
            Write(HOOK_CODE, hook);
            if (!Read(HOOK_CODE, hook.Length).SequenceEqual(hook)) throw new LarkError("hook did not read back");
        }
        Switch(HOOK_CODE);
        Write(GADGET_CODE, ops);
        if (!Read(GADGET_CODE, ops.Length).SequenceEqual(ops)) throw new LarkError("gadget did not read back");
        uint[] st;
        Run(new Ops(), out st);
        if (st[3] != FAULT_TABLE) throw new LarkError(string.Format("gadget fault table not active (VTOR {0:x8})", st[3]));
        return st[3];
    }

    void SendOps(Ops o)
    {
        if (o.List.Count > 256 || o.Calls.Count > 64) throw new LarkError("op list too long");
        var blob = new List<byte>(Words((uint)o.List.Count, 0, 0, 0));
        foreach (var op in o.List) blob.AddRange(Words(op));
        Write(GADGET_ARGS, blob.ToArray());
        if (o.Calls.Count > 0) Write(CALL_ARGS, o.Calls.SelectMany(a => Words(a)).ToArray());
    }

    void Call(bool wait, TimeSpan timeout)
    {
        Write(HOOK_CTL + 4, Words(GADGET_CODE, 0));
        Write(HOOK_CTL, Words(HOOK_ARM)); // armed last
        if (!wait) return;
        var sw = Stopwatch.StartNew();
        while (true)
        {
            if (U32(Read(HOOK_CTL + 8, 4, timeout), 0) == HOOK_DONE) return;
            if (sw.Elapsed > timeout) throw new LarkError("gadget did not return");
        }
    }

    public uint[] Run(Ops o, out uint[] st)
    {
        SendOps(o);
        Call(true, TimeSpan.FromSeconds(30));
        var head = Read(GADGET_BUF, 64);
        st = new uint[16];
        for (int i = 0; i < 16; i++) st[i] = U32(head, i * 4);
        if (st[1] != 0) throw new LarkError(string.Format("gadget faulted {0} time(s): CFSR {1:x8} BFAR {2:x8} (first op {3})", st[1], st[4], st[6], st[8]));
        int n = (int)st[0];
        var vals = new uint[n];
        if (n > 0) { var raw = Read(GADGET_BUF + 64, 4 * n); for (int i = 0; i < n; i++) vals[i] = U32(raw, i * 4); }
        return vals;
    }
    public uint[] Run(Ops o) { uint[] st; return Run(o, out st); }

    // Lower the CV ceiling, read the battery, stop charging at >= 4.0 V (power.py, ts17.rs)
    public string ChargerGuard()
    {
        var v = Run(new Ops().Rmw(CHG_CTL, CHG_CV_MASK, 0).Delay(3000).R(CHG_CTL)
                             .W(ADC_PEND, 2).Poll(ADC_PEND, 2, 2).R(BAT_ADC));
        uint ctl = v[0], spins = v[1], bat = v[2];
        bool fresh = spins != 0xffffffff;
        uint mv = (bat & 0x3fff) * 300 / 1024;
        bool charging = (ctl & CHG_STOP) == 0;
        bool stopped = false;
        if (charging && (mv >= CHARGE_STOP_MV || !fresh)) { Run(new Ops().Rmw(CHG_CTL, 0, CHG_STOP)); stopped = true; }
        return string.Format("cell {0}, charger {1}", fresh ? mv + " mV" : "unread",
            stopped ? "stopped" : charging ? "on (CV guarded)" : "off");
    }

    // mbrec's NOR + cache setup; raw = randomizer off (stored cells)
    public void NorSetup(bool raw)
    {
        Run(new Ops().W(0x40001020, 0x102).W(CACHE_CTL, 0)
            .Rmw(0x40001004, 0, 1u << 8).Delay(2000)
            .Rmw(0x40000000, 1u << 8, 0).Delay(200)
            .Rmw(0x40000000, 0, 1u << 8).Delay(2000)
            .W(CACHE_CTL, 0x21).Invalidate()
            .Rmw(NOR_CTL, 0, 0x00300000)
            .Rmw(NOR_CTL, RANDOMIZER, raw ? 0 : RANDOMIZER)
            .Rmw(NOR_CTL, 0x100, 0));
    }

    public byte[] ReadChunk(uint off)
    {
        Run(new Ops().W(REMAP2, 0).W(REMAP2 + 4, 0).Invalidate()
                     .W(REMAP2, WINDOW | 0xf).W(REMAP2 + 4, off).Invalidate()
                     .Copy(WINDOW, COPY_BUF, CHUNK));
        return Read(COPY_BUF, (int)CHUNK);
    }

    // ---- NOR writes (the boot ROM's own erase/program calls) ----
    // The boot ROM's SPI-NOR API, info = 0: SPI0, one data line.
    public const uint ROM_NOR_READ = 0x4219, ROM_NOR_WRITE = 0x42dd, ROM_NOR_ERASE = 0x4135;
    public const uint SECTOR = 0x1000, WR_LO = 0x14000, WR_HI = 0x1bb000, RESCUE = 0x14000;
    public const uint REMAP0 = 0x40010300, XIP_BASE = 0x10000000;
    // The only bytes sector RESCUE may take besides stock's own: the frozen
    // rescue stub v2 (rescue.bin), as the CPU reads it.
    public const string STUB_SHA256 = "aa13ea64f60a71227ae55318f91dac94d0f0e7220b6bf73f98b6067367c44f0f";
    // This player's raw backup (dumps/ts17-stock-raw-a.bin): restores are checked against it.
    public const string BACKUP_SHA256 = "1e1bb865f55c0d76e5afac78a4ae119c2bd31179eea073455f4720eda075c92a";
    public byte[] StockRescueCells; // set by the caller from the verified backup, or null

    static string Sha(byte[] b) { using (var s = System.Security.Cryptography.SHA256.Create()) return BitConverter.ToString(s.ComputeHash(b)).Replace("-", "").ToLowerInvariant(); }

    // Stored cells through the ROM's read (needs NorSetup first)
    public byte[] RomRead(uint addr, uint n)
    {
        if (n > CHUNK) throw new LarkError("rom read over 32 KiB");
        var v = Run(new Ops().Call(ROM_NOR_READ, new uint[] { 0, addr, COPY_BUF, n }));
        return Read(COPY_BUF, (int)n);
    }

    void Guard(uint addr, byte[] cells)
    {
        if (addr < WR_LO || addr >= WR_HI || addr % SECTOR != 0 || cells.Length != SECTOR)
            throw new LarkError(string.Format("refusing to write NOR 0x{0:x6}: only whole sectors in fw0_sys 0x{1:x}-0x{2:x}", addr, WR_LO, WR_HI));
        if (addr == RESCUE)
        {
            bool stub = Sha(new Rdm().Decode(cells, Rdm.XIP_RUN)) == STUB_SHA256;
            bool stock = StockRescueCells != null && cells.SequenceEqual(StockRescueCells);
            if (!stub && !stock) throw new LarkError("refusing sector 0x14000: neither the pinned rescue stub nor stock's own cells");
        }
    }

    // Erase, program (unless blank) and verify one sector of stored cells
    public void WriteSector(uint addr, byte[] cells)
    {
        Guard(addr, cells);
        var v = Run(new Ops().Call(ROM_NOR_ERASE, new uint[] { 0, addr, SECTOR, 0 }));
        if (v.Length == 0 || v[0] != 0) throw new LarkError(string.Format("erase 0x{0:x6} failed (0x{1:x})", addr, v.Length > 0 ? v[0] : 0xffffffff));
        if (cells.Any(b => b != 0xff))
        {
            Write(COPY_BUF, cells);
            if (!Read(COPY_BUF, (int)SECTOR).SequenceEqual(cells)) throw new LarkError("sector buffer did not read back");
            v = Run(new Ops().Call(ROM_NOR_WRITE, new uint[] { 0, addr, COPY_BUF, SECTOR }));
            if (v.Length == 0 || v[0] != 0) throw new LarkError(string.Format("program 0x{0:x6} failed (0x{1:x})", addr, v.Length > 0 ? v[0] : 0xffffffff));
        }
        if (!RomRead(addr, SECTOR).SequenceEqual(cells)) throw new LarkError(string.Format("verify failed at 0x{0:x6}", addr));
    }

    // Run the image at NOR slot in place: remap entry 0 (XIP_BASE) onto it, randomizer on,
    // then its reset vector with token in r0. Never returns to the ROM.
    public void Launch(uint slot, uint reset, uint token)
    {
        NorSetup(false);
        SendOps(new Ops().W(REMAP0, 0).W(REMAP0 + 4, 0).Invalidate()
                         .W(REMAP0, XIP_BASE | 0xf).W(REMAP0 + 4, slot).Invalidate()
                         .Call(reset & ~1u, new uint[] { token, 0, 0, 0 }));
        Call(false, TimeSpan.Zero);
    }

    // Watchdog reset with the download-mode word cleared: boots what is flashed
    public void Boot()
    {
        SendOps(new Ops().W(BOOT_MODE, 0).W(WDT_CTL, 0x5f).Delay(0xffffffff));
        Call(false, TimeSpan.Zero);
    }
}

// NOR data randomizer (NOR_CTL bit 12), the model from the earlier
// host tools (fitted to NOR dumps). Randomized reads descramble;
// writes store bytes as given, so an image is encoded before it is written.
// XIP lines restart the keystream every 32 bytes.
class Rdm
{
    static readonly byte[] K0 = { 0xce, 0xb9, 0xb0, 0xb3, 0x86, 0x6b, 0xd0, 0x75, 0x9d, 0x1e, 0xda, 0x96, 0xbc, 0x5c, 0xeb, 0xb5, 0x1f, 0x5a,
        0x63, 0x13, 0x70, 0x06, 0xdc, 0x28, 0xc1, 0xc6, 0x98, 0x24, 0x6c, 0xa8, 0xc3, 0xc2, 0x82, 0xa1, 0x94, 0x6c };
    static readonly byte[] G0 = { 0x00, 0x02, 0x87, 0x8b, 0x10, 0x60, 0x06, 0x0d, 0x1e, 0x7f, 0xbc, 0x7c, 0xbf, 0xfc, 0x3e, 0xf9, 0x15, 0x2a,
        0x93, 0xa0, 0x63, 0x45, 0xaa, 0x71, 0x42, 0xc6, 0x2c, 0xbf, 0xff, 0x1f, 0x4d, 0x88, 0x92, 0x47, 0x5a, 0xc2 };
    static readonly int[] TAPS = { 1, 4, 5, 6, 8, 10, 12, 13, 22, 26, 27, 28, 30, 31 };
    public const int XIP_RUN = 32, BOOT_RUN = 512;
    readonly byte[] k = Extend(K0), g = Extend(G0);

    static byte[] Extend(byte[] seed)
    {
        var x = new byte[BOOT_RUN];
        Array.Copy(seed, x, 36);
        for (int i = 36; i < BOOT_RUN; i++) { int v = 0; foreach (int e in TAPS) v ^= x[i - e]; x[i] = (byte)v; }
        return x;
    }

    static int Parity(int v) { v &= 0x3c; v ^= v >> 4; v ^= v >> 2; v ^= v >> 1; return v & 1; }

    byte[] Transform(byte[] data, int run, bool encode)
    {
        if (data.Length % run != 0) throw new LarkError("length must be a multiple of the run");
        var o = new byte[data.Length];
        var mask = new byte[run];
        for (int c = 0; c < data.Length; c += run)
        {
            Array.Copy(k, mask, run);
            for (int b = 0; b < run; b++)
            {
                o[c + b] = (byte)(data[c + b] ^ mask[b]);
                int cell = encode ? o[c + b] : data[c + b];
                if (Parity(cell) == 1) for (int j = b + 1; j < run; j++) mask[j] ^= g[j - b];
            }
        }
        return o;
    }
    public byte[] Encode(byte[] plain, int run) { return Transform(plain, run, true); }
    public byte[] Decode(byte[] cells, int run) { return Transform(cells, run, false); }

    // rdm.rs test vectors
    public void SelfTest()
    {
        Func<string, byte[]> h = s => Enumerable.Range(0, s.Length / 2).Select(i => Convert.ToByte(s.Substring(2 * i, 2), 16)).ToArray();
        Func<byte[], byte[], bool> eq = (a, b) => a.SequenceEqual(b);
        var seq = Enumerable.Range(0, 32).Select(i => (byte)i).ToArray();
        if (!eq(k.Skip(504).ToArray(), h("9c8ffe4fbaf307c8")) || !eq(g.Skip(504).ToArray(), h("95b9c2847e8b2046"))
            || !eq(Encode(new byte[32], 32), h("ceb9b2340ffc3b617508b64ac72a02a5bcbba7fdaddf8d2c49f292b70f2b4034"))
            || !eq(Encode(seq, 32), h("ceb8b0370bfbb86ae4f4d6d32fabd41908252c9bb6b02ef68a7aeec06846f9a5"))
            || !eq(Encode(Enumerable.Repeat((byte)0xff, 32).ToArray(), 32), h("31464dcbf003c49e8af749b538d5fd5a43445802522072d3b60d6d48f0d4bfcb"))
            || !eq(Decode(Encode(seq, 32), 32), seq))
            throw new LarkError("randomizer model fails its test vectors");
    }
}

static class Program
{
    static string Dir { get { return AppDomain.CurrentDomain.BaseDirectory; } }
    static byte[] Payload(string name) { return File.ReadAllBytes(Path.Combine(Dir, name)); }

    static void Note(string fmt, params object[] a) { Console.Error.WriteLine(fmt, a); }

    static string Sha(byte[] b) { using (var s = SHA256.Create()) return BitConverter.ToString(s.ComputeHash(b)).Replace("-", "").ToLowerInvariant(); }

    static uint Num(string s) { return s.StartsWith("0x") ? Convert.ToUInt32(s.Substring(2), 16) : uint.Parse(s); }

    static void Hex(uint addr, byte[] d)
    {
        for (int i = 0; i < d.Length; i += 16)
        {
            var row = d.Skip(i).Take(16).ToArray();
            Console.WriteLine("{0:x8}  {1,-48} {2}", addr + i, string.Join(" ", row.Select(b => b.ToString("x2"))),
                new string(row.Select(b => b >= 32 && b < 127 ? (char)b : '.').ToArray()));
        }
    }

    static string ModelText(byte[] head)
    {
        int at = 0x1338, end = at;
        while (end < at + 32 && head[end] != 0) end++;
        return Encoding.ASCII.GetString(head, at, end - at);
    }

    static byte[] LoadBackup(string path)
    {
        var b = File.ReadAllBytes(path);
        if (b.Length != Lark.FLASH_SIZE || Sha(b) != Lark.BACKUP_SHA256) throw new LarkError("that is not this player's verified raw backup");
        return b;
    }

    // All 4 MiB of stored cells read through the XIP window (randomizer off), against the backup
    static string CompareAll(Lark l, byte[] bak)
    {
        l.NorSetup(true);
        var diff = new List<string>();
        for (uint off = 0; off < Lark.FLASH_SIZE; off += Lark.CHUNK)
        {
            var d = l.ReadChunk(off);
            for (uint s = 0; s < Lark.CHUNK; s += Lark.SECTOR)
                for (uint i = 0; i < Lark.SECTOR; i++)
                    if (d[s + i] != bak[off + s + i]) { diff.Add(string.Format("0x{0:x6}", off + s)); break; }
        }
        return diff.Count == 0 ? "all 4 MiB identical to the backup"
            : string.Format("{0} sector(s) differ from the backup: {1}", diff.Count, string.Join(" ", diff.Take(40)));
    }

    static Lark Open(bool install)
    {
        var l = new Lark(5);
        if (install) l.Install(Payload("hook.bin"), Payload("ops.bin"));
        return l;
    }

    static int Main(string[] args)
    {
        if (args.Length == 0)
        {
            Console.WriteLine("lark list | kick | ident | probe | guard | peek ADDR LEN | save ADDR LEN OUT | cpusave ADDR LEN OUT | call BIN ADDR [args] | nor-scratch BACKUP | nor-verify BACKUP | nor-stub BACKUP | nor-image FILE | nor-restore BACKUP [START END] | launch [TOKEN] | r32 ADDR... | dump OUT [--plain] | boot");
            return 2;
        }
        try
        {
            switch (args[0])
            {
                case "list":
                    Console.WriteLine("stock disk 10d6:b00b: {0}", Link.Present(Lark.VID, Lark.PID_STOCK) ? "present" : "-");
                    Console.WriteLine("download   10d6:10d6: {0}", Link.Present(Lark.VID, Lark.PID_ADFU) ? "present" : "-");
                    foreach (var p in Link.Paths(Lark.VID, Lark.PID_STOCK).Concat(Link.Paths(Lark.VID, Lark.PID_ADFU))) Console.WriteLine("  " + p);
                    return 0;
                case "kick":
                {
                    using (var s = new Link(Lark.VID, Lark.PID_STOCK, 5))
                    {
                        s.Drain();
                        var ident = Encoding.ASCII.GetString(s.Exec(new byte[] { 0xcc, 0, 0, 0, 0, 0 }, 6, 11, null, TimeSpan.FromSeconds(2)));
                        if (ident != "ACTIONSUSBD") throw new LarkError("unexpected stock identity " + ident + "; not sending the reboot");
                        s.Exec(new byte[] { 0xcb, 0, 0, 0, 0, 0 }, 6, 2, null, TimeSpan.FromSeconds(2));
                        Note("{0} acknowledged 0xCB: rebooting into download mode", ident);
                    }
                    var sw = Stopwatch.StartNew();
                    while (sw.Elapsed.TotalSeconds < 30 && !Link.Present(Lark.VID, Lark.PID_ADFU)) Thread.Sleep(200);
                    if (!Link.Present(Lark.VID, Lark.PID_ADFU)) throw new LarkError("no download mode within 30 s");
                    Console.WriteLine("download mode after {0:F1} s", sw.Elapsed.TotalSeconds);
                    return 0;
                }
                case "ident":
                    using (var l = Open(false)) Console.WriteLine("chip 0x{0:x4}", l.Identify());
                    return 0;
                case "probe":
                    using (var l = Open(false))
                    {
                        Console.WriteLine("chip   0x{0:x4}", l.Identify());
                        Console.WriteLine("vtor   {0:x8} (gadget fault table)", l.Install(Payload("hook.bin"), Payload("ops.bin")));
                        Console.WriteLine("cpuid  {0:x8}", l.Run(new Ops().R(0xE000ED00))[0]);
                        l.NorSetup(false);
                        var head = l.ReadChunk(0);
                        Console.WriteLine("acpt   {0}", Encoding.ASCII.GetString(head, 0x1000, 4));
                        Console.WriteLine("model  {0}", ModelText(head));
                        Console.WriteLine("power  {0}", l.ChargerGuard());
                    }
                    return 0;
                case "guard":
                    using (var l = Open(true)) Console.WriteLine(l.ChargerGuard());
                    return 0;
                case "peek":
                    using (var l = Open(false)) Hex(Num(args[1]), l.Read(Num(args[1]), (int)Num(args[2])));
                    return 0;
                case "save":
                    // save ADDR LEN OUT: ROM-read memory twice, compare, write raw bytes
                    using (var l = Open(false))
                    {
                        uint a = Num(args[1]); int n = (int)Num(args[2]);
                        var d1 = l.Read(a, n); var d2 = l.Read(a, n);
                        for (int i = 0; i < n; i++)
                            if (d1[i] != d2[i]) throw new LarkError(string.Format("0x{0:x8} reads inconsistently", a + i));
                        File.WriteAllBytes(args[3], d1);
                        Console.WriteLine("{0}: {1} bytes from 0x{2:x8}, two reads agree, sha256 {3}", args[3], n, a, Sha(d1));
                    }
                    return 0;
                case "nor-scratch":
                {
                    // nor-scratch BACKUP: step 1 of docs/flash-plan.md. Program a pattern into the blank
                    // sector 0x1ba000, verify, erase it back to blank, then compare all 4 MiB with the backup.
                    var bak = LoadBackup(args[1]);
                    const uint S = 0x1ba000;
                    if (bak.Skip((int)S).Take((int)Lark.SECTOR).Any(b => b != 0xff)) throw new LarkError("scratch sector is not blank in the backup");
                    using (var l = Open(true))
                    {
                        Note(l.ChargerGuard());
                        l.NorSetup(true);
                        if (l.RomRead(S, Lark.SECTOR).Any(b => b != 0xff)) throw new LarkError("scratch sector is not blank on the player");
                        var pat = new byte[Lark.SECTOR];
                        for (int i = 0; i < pat.Length; i++) pat[i] = (byte)(i * 13 + 0x5a + (i >> 8));
                        var sw = Stopwatch.StartNew();
                        l.WriteSector(S, pat);
                        Console.WriteLine("0x{0:x6}: pattern programmed and read back ({1} ms)", S, sw.ElapsedMilliseconds);
                        sw.Restart();
                        l.WriteSector(S, Enumerable.Repeat((byte)0xff, (int)Lark.SECTOR).ToArray());
                        Console.WriteLine("0x{0:x6}: erased back to blank and read back ({1} ms)", S, sw.ElapsedMilliseconds);
                        Console.WriteLine(CompareAll(l, bak));
                    }
                    return 0;
                }
                case "nor-verify":
                    // nor-verify BACKUP: read all 4 MiB of stored cells, list sectors that differ from the backup
                    using (var l = Open(true)) { var bak = LoadBackup(args[1]); Note(l.ChargerGuard()); Console.WriteLine(CompareAll(l, bak)); }
                    return 0;
                case "nor-stub":
                {
                    // nor-stub BACKUP: step 2. Write the pinned rescue stub into 0x14000, only over stock's own
                    // first sector (or over the stub itself). Does not reset.
                    var bak = LoadBackup(args[1]);
                    var stub = Payload("rescue.bin");
                    if (Sha(stub) != Lark.STUB_SHA256 || stub.Length != Lark.SECTOR) throw new LarkError("rescue.bin is not the pinned stub");
                    var rdm = new Rdm();
                    var cells = rdm.Encode(stub, Rdm.XIP_RUN);
                    var stock = bak.Skip((int)Lark.RESCUE).Take((int)Lark.SECTOR).ToArray();
                    using (var l = Open(true))
                    {
                        Note(l.ChargerGuard());
                        l.NorSetup(true);
                        var cur = l.RomRead(Lark.RESCUE, Lark.SECTOR);
                        if (cur.SequenceEqual(cells)) { Console.WriteLine("0x14000 already holds the pinned stub"); return 0; }
                        if (!cur.SequenceEqual(stock)) throw new LarkError("0x14000 holds neither stock's sector nor the stub: stopping");
                        var sw = Stopwatch.StartNew();
                        l.WriteSector(Lark.RESCUE, cells);
                        Console.WriteLine("0x14000: pinned rescue stub written and read back ({0} ms)", sw.ElapsedMilliseconds);
                    }
                    return 0;
                }
                case "nor-image":
                {
                    // nor-image FILE: write a flat image (as the CPU reads it, linked at 0x10001000) to NOR
                    // 0x15000 onwards, behind the stub; only sectors that differ. Vectors checked as the stub does.
                    var plain = File.ReadAllBytes(args[1]);
                    if (plain.Length >= 4 && plain[0] == 0x7f && plain[1] == (byte)'E') throw new LarkError("that is an ELF file: give the objcopy -O binary image");
                    uint sp = BitConverter.ToUInt32(plain, 0), reset = BitConverter.ToUInt32(plain, 4);
                    if (sp - 0x01000001u >= 0x24000u || (reset & 1) == 0 || reset - 0x10001000u >= Lark.WR_HI - 0x15000u)
                        throw new LarkError(string.Format("the stub would refuse these vectors (SP {0:x8}, reset {1:x8})", sp, reset));
                    int len = (plain.Length + (int)Lark.SECTOR - 1) & ~((int)Lark.SECTOR - 1);
                    if (0x15000 + len > Lark.WR_HI) throw new LarkError("image too large for fw0_sys");
                    var padded = Enumerable.Repeat((byte)0xff, len).ToArray(); Buffer.BlockCopy(plain, 0, padded, 0, plain.Length);
                    var cells = new Rdm().Encode(padded, Rdm.XIP_RUN);
                    using (var l = Open(true))
                    {
                        Note(l.ChargerGuard());
                        l.NorSetup(true);
                        int wrote = 0;
                        for (int off = 0; off < len; off += (int)Lark.SECTOR)
                        {
                            uint a = 0x15000u + (uint)off;
                            var want = cells.Skip(off).Take((int)Lark.SECTOR).ToArray();
                            if (l.RomRead(a, Lark.SECTOR).SequenceEqual(want)) continue;
                            l.WriteSector(a, want); wrote++;
                        }
                        Console.WriteLine("{0}: {1} bytes at NOR 0x15000 (XIP 0x10001000), {2} of {3} sectors written and read back, sha256 {4}",
                            Path.GetFileName(args[1]), plain.Length, wrote, len / (int)Lark.SECTOR, Sha(plain));
                    }
                    return 0;
                }
                case "nor-restore":
                {
                    // nor-restore BACKUP [START END]: put stock's cells back where they differ (default all of fw0_sys)
                    var bak = LoadBackup(args[1]);
                    uint lo = args.Length > 3 ? Num(args[2]) : Lark.WR_LO, hi = args.Length > 3 ? Num(args[3]) : Lark.WR_HI;
                    using (var l = Open(true))
                    {
                        l.StockRescueCells = bak.Skip((int)Lark.RESCUE).Take((int)Lark.SECTOR).ToArray();
                        Note(l.ChargerGuard());
                        l.NorSetup(true);
                        int wrote = 0;
                        for (uint a = lo; a < hi; a += Lark.SECTOR)
                        {
                            var want = bak.Skip((int)a).Take((int)Lark.SECTOR).ToArray();
                            if (l.RomRead(a, Lark.SECTOR).SequenceEqual(want)) continue;
                            l.WriteSector(a, want); wrote++;
                            Note("  0x{0:x6} restored", a);
                        }
                        Console.WriteLine("{0} sector(s) restored; {1}", wrote, CompareAll(l, bak));
                    }
                    return 0;
                }
                case "launch":
                {
                    // launch [TOKEN]: run what fw0_sys holds from download mode, as the boot chain would
                    // (XIP 0x10000000 = NOR 0x14000, its vector word 1). Does not wait.
                    uint token = args.Length > 1 ? Num(args[1]) : 0;
                    using (var l = Open(true))
                    {
                        l.NorSetup(true);
                        var v = new Rdm().Decode(l.RomRead(Lark.RESCUE, 32), Rdm.XIP_RUN);
                        uint reset = BitConverter.ToUInt32(v, 4);
                        Console.WriteLine("fw0_sys vectors: SP {0:x8}, reset {1:x8}; launching", BitConverter.ToUInt32(v, 0), reset);
                        l.Launch(Lark.RESCUE, reset, token);
                    }
                    return 0;
                }
                case "rdmcheck":
                {
                    // rdmcheck RAW XIP: offline, no player. Test vectors, then decode(raw) == xip and
                    // encode(xip) == raw over fw0_sys (NOR 0x14000-0x1bb000), 32-byte XIP runs.
                    var rdm = new Rdm(); rdm.SelfTest();
                    var raw = File.ReadAllBytes(args[1]); var xip = File.ReadAllBytes(args[2]);
                    int a = 0x14000, n = 0x1bb000 - 0x14000;
                    var r = raw.Skip(a).Take(n).ToArray(); var x = xip.Skip(a).Take(n).ToArray();
                    int d1 = 0, d2 = 0; var dec = rdm.Decode(r, Rdm.XIP_RUN); var enc = rdm.Encode(x, Rdm.XIP_RUN);
                    for (int i = 0; i < n; i++) { if (dec[i] != x[i]) d1++; if (enc[i] != r[i]) d2++; }
                    Console.WriteLine("test vectors ok; fw0_sys: decode(raw) differs from xip in {0} bytes, encode(xip) differs from raw in {1} bytes", d1, d2);
                    return d1 == 0 && d2 == 0 ? 0 : 1;
                }
                case "zero":
                    // zero ADDR LEN: clear SRAM (e.g. a report block before a boot test); 0x01100000-0x0114ffff only
                    using (var l = Open(false))
                    {
                        uint a = Num(args[1]); int n = (int)Num(args[2]);
                        if (a < 0x01100000 || a + n > 0x01150000) throw new LarkError("zero only clears 0x01100000-0x0114ffff");
                        l.Write(a, new byte[n]);
                        if (l.Read(a, n).Any(b => b != 0)) throw new LarkError("did not clear");
                        Console.WriteLine("cleared {0} bytes at 0x{1:x8}", n, a);
                    }
                    return 0;
                case "put":
                    // put FILE ADDR: copy a data file into SRAM for a RAM test (e.g. a disk image), read it
                    // back, and write it again if it differs (up to 3 tries). Data-only SRAM 0x01068000-0x0107dfff.
                    using (var l = Open(false))
                    {
                        var data = File.ReadAllBytes(args[1]); uint a = Num(args[2]);
                        if (a < 0x01068000 || a + data.Length > 0x0107e000) throw new LarkError("put only writes 0x01068000-0x0107dfff");
                        for (int attempt = 1; ; attempt++)
                        {
                            l.Write(a, data);
                            if (l.Read(a, data.Length).SequenceEqual(data)) { Console.WriteLine("put {0} bytes at 0x{1:x8} (try {2})", data.Length, a, attempt); break; }
                            if (attempt == 3) throw new LarkError("put did not read back");
                        }
                    }
                    return 0;
                case "wtest":
                    // wtest ADDR LEN [gadget]: write a counting pattern to SRAM, read it back twice, list mismatches
                    using (var l = Open(args.Length > 3))
                    {
                        uint a = Num(args[1]); int n = (int)Num(args[2]);
                        var pat = new byte[n];
                        for (int i = 0; i < n; i++) pat[i] = (byte)(i * 7 + 1);
                        l.Write(a, pat);
                        var r1 = l.Read(a, n); var r2 = l.Read(a, n);
                        int bad = 0;
                        for (int i = 0; i < n; i++)
                            if (r1[i] != pat[i] || r2[i] != pat[i])
                            {
                                if (bad++ < 40) Console.WriteLine("  +0x{0:x4}: wrote {1:x2} read {2:x2} then {3:x2}", i, pat[i], r1[i], r2[i]);
                            }
                        Console.WriteLine("{0} of {1} bytes differ", bad, n);
                    }
                    return 0;
                case "call":
                    // call BIN ADDR [a0 a1 a2 a3]: load a RAM test program (linked at ADDR) into SRAM,
                    // run it through the gadget's CALL op (Thumb bit added), print its return value.
                    // RAM only: a reset forgets it. Keep ADDR in 0x0101b000..0x0101bfff (free and executable in ADFU; see ramtest/link.ld).
                    // 0x0101c000 up is the USB controller's: download mode's own traffic changes it (2026-12-16).
                    using (var l = Open(true))
                    {
                        var bin = File.ReadAllBytes(args[1]); uint a = Num(args[2]);
                        if (Environment.GetEnvironmentVariable("LARK_ANYADDR") == null && (a < 0x0101b000 || a + bin.Length > 0x0101c000)) throw new LarkError("load range must stay inside 0x0101b000..0x0101bfff");
                        var pad = new byte[(bin.Length + 3) & ~3]; Buffer.BlockCopy(bin, 0, pad, 0, bin.Length);
                        l.Write(a, pad);
                        var back = l.Read(a, pad.Length);
                        for (int i = 0; i < pad.Length; i++) if (back[i] != pad[i]) throw new LarkError("upload verify failed");
                        var ca = new uint[4];
                        for (int i = 0; i < 4 && 3 + i < args.Length; i++) ca[i] = Num(args[3 + i]);
                        var r = l.Run(new Ops().Call(a, ca));
                        Console.WriteLine("returned 0x{0:x8}", r.Length > 0 ? r[0] : 0);
                    }
                    return 0;
                case "cpusave":
                    // cpusave ADDR LEN OUT: CPU-copy memory (ROM, peripherals' shadow, PSRAM) into
                    // SRAM with the gadget, ROM-read it out; twice, compared. Stops at a fault.
                    using (var l = Open(true))
                    {
                        uint a = Num(args[1]); uint n = Num(args[2]);
                        var img = new byte[n];
                        for (int pass = 0; pass < 2; pass++)
                            for (uint off = 0; off < n; off += Lark.CHUNK)
                            {
                                uint k = Math.Min(Lark.CHUNK, n - off);
                                l.Run(new Ops().Copy(a + off, Lark.COPY_BUF, k));
                                var d = l.Read(Lark.COPY_BUF, (int)k);
                                for (int i = 0; i < k; i++)
                                {
                                    if (pass == 0) img[off + i] = d[i];
                                    else if (img[off + i] != d[i]) throw new LarkError(string.Format("0x{0:x8} reads inconsistently", a + off + i));
                                }
                            }
                        File.WriteAllBytes(args[3], img);
                        Console.WriteLine("{0}: {1} bytes from 0x{2:x8} (CPU reads), two passes agree, sha256 {3}", args[3], n, a, Sha(img));
                    }
                    return 0;
                case "keywatch":
                {
                    // keywatch [SECONDS]: download mode, registers only (nothing kept past a reset). Turns on
                    // GPIO27's input buffer (stock keygpio pin), then polls the key ladder 0x40004224, on/off
                    // 0x40004108 bit 17 and the GPIO input ports; prints each press with its ladder levels.
                    int secs = args.Length > 1 ? (int)Num(args[1]) : 40;
                    const uint LADDER = 0x40004224, ONOFF = 0x40004108, ONOFF_BIT = 1u << 17, G27 = 0x40068004 + 4 * 27;
                    using (var l = Open(true))
                    {
                        uint g27 = l.Run(new Ops().R(G27))[0];
                        l.Run(new Ops().W(G27, g27 | 0x80));
                        var o = new Ops().R(LADDER).R(ONOFF).R(0x40068230).R(0x40068234).R(0x40068238);
                        var v0 = l.Run(o);
                        uint idle = v0[0] & 0x3fff, onoff = v0[1] & ONOFF_BIT;
                        uint[] gpio = { v0[2], v0[3], v0[4] };
                        Console.WriteLine("GPIO27 CTL {0:x8} -> {1:x8}; idle ladder 0x{2:x4}, on/off {3}, GPIO in A {4:x8} B {5:x8} C {6:x8}",
                            g27, g27 | 0x80, idle, onoff != 0 ? 1 : 0, gpio[0], gpio[1], gpio[2]);
                        Console.WriteLine("watching for {0} s: press each key once, about a second each", secs);
                        var sw = Stopwatch.StartNew();
                        var press = new List<uint>(); double pressT = 0; int away = 0, back = 0, samples = 0;
                        var summary = new List<string>();
                        while (sw.Elapsed.TotalSeconds < secs)
                        {
                            var v = l.Run(o); samples++;
                            double t = sw.Elapsed.TotalSeconds;
                            uint lv = v[0] & 0x3fff;
                            int d = Math.Abs((int)lv - (int)idle);
                            if (press.Count == 0)
                            {
                                if (d > 0x180) { if (++away >= 2) { press.Add(lv); pressT = t; away = 0; } }
                                else away = 0;
                            }
                            else
                            {
                                if (d <= 0x100) { if (++back >= 2) {
                                    var s = press.OrderBy(x => x).ToList();
                                    string line = string.Format("{0,6:F2} s  ladder 0x{1:x4} (min 0x{2:x4} max 0x{3:x4}, {4} samples, {5:F1} s)",
                                        pressT, s[s.Count / 2], s[0], s[s.Count - 1], s.Count, t - pressT);
                                    Console.WriteLine(line); summary.Add(line); press.Clear(); back = 0; } }
                                else { back = 0; press.Add(lv); }
                            }
                            if ((v[1] & ONOFF_BIT) != onoff)
                            {
                                onoff = v[1] & ONOFF_BIT;
                                string line = string.Format("{0,6:F2} s  on/off bit 17 -> {1}", t, onoff != 0 ? 1 : 0);
                                Console.WriteLine(line); summary.Add(line);
                            }
                            for (int p = 0; p < 3; p++)
                                if (v[2 + p] != gpio[p])
                                {
                                    uint x = v[2 + p] ^ gpio[p];
                                    for (int b = 0; b < 32; b++)
                                        if ((x >> b & 1) != 0)
                                        {
                                            string line = string.Format("{0,6:F2} s  GPIO{1} -> {2}", t, 32 * p + b, v[2 + p] >> b & 1);
                                            Console.WriteLine(line); summary.Add(line);
                                        }
                                    gpio[p] = v[2 + p];
                                }
                            Thread.Sleep(8);
                        }
                        Console.WriteLine("{0} samples in {1:F0} s ({2:F1} ms each); {3} events", samples, sw.Elapsed.TotalSeconds,
                            sw.Elapsed.TotalMilliseconds / samples, summary.Count);
                    }
                    return 0;
                }
                case "r32":
                    using (var l = Open(true))
                    {
                        var o = new Ops();
                        foreach (var a in args.Skip(1)) o.R(Num(a));
                        var v = l.Run(o);
                        for (int i = 0; i < v.Length; i++) Console.WriteLine("{0:x8}: {1:x8}", Num(args[i + 1]), v[i]);
                    }
                    return 0;
                case "dump":
                {
                    bool plain = args.Contains("--plain");
                    string outPath = args[1];
                    using (var l = Open(true))
                    {
                        Note(l.ChargerGuard());
                        l.NorSetup(!plain);
                        var img = new byte[Lark.FLASH_SIZE];
                        var sw = Stopwatch.StartNew();
                        for (uint off = 0; off < Lark.FLASH_SIZE; off += Lark.CHUNK)
                        {
                            Buffer.BlockCopy(l.ReadChunk(off), 0, img, (int)off, (int)Lark.CHUNK);
                            if ((off / Lark.CHUNK) % 16 == 15) Note("  read {0} KiB ({1:F0} s)", (off + Lark.CHUNK) / 1024, sw.Elapsed.TotalSeconds);
                        }
                        Note("second pass: comparing");
                        for (uint off = 0; off < Lark.FLASH_SIZE; off += Lark.CHUNK)
                        {
                            var again = l.ReadChunk(off);
                            for (int i = 0; i < Lark.CHUNK; i++)
                                if (again[i] != img[off + i]) throw new LarkError(string.Format("flash at 0x{0:x6} reads inconsistently", off + i));
                        }
                        File.WriteAllBytes(outPath, img);
                        string sha = Sha(img);
                        File.WriteAllText(outPath + ".sha256", sha + "  " + Path.GetFileName(outPath) + "\n");
                        Console.WriteLine("{0}: {1} bytes, {2} cells, two reads agree, sha256 {3}", outPath, img.Length, plain ? "descrambled (XIP view)" : "raw", sha);
                    }
                    return 0;
                }
                case "boot":
                    using (var l = Open(true)) { l.Boot(); Console.WriteLine("watchdog reset sent: booting what is flashed"); }
                    return 0;
                default:
                    Console.Error.WriteLine("unknown command " + args[0]);
                    return 2;
            }
        }
        catch (LarkError e) { Console.Error.WriteLine("lark: " + e.Message); return 1; }
    }
}
