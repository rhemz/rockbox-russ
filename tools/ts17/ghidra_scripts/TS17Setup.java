// Pre-analysis setup for the TS17 (Actions Lark, Cortex-M4F) stock fw0_sys image,
// imported raw at 0x10000000 as ARM:LE:32:Cortex.
//
// Adds the memory map (boot ROM image, SRAM, PSRAM, peripherals, SCS), marks
// the XIP image Thumb, and seeds functions from the vector table and from
// aligned words that point at a Thumb PUSH prologue inside the image.
//
// Script args (optional): path to the boot ROM dump (64 KiB at 0x0).
//@category TS17
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.*;
import ghidra.program.model.listing.*;
import ghidra.program.model.mem.*;
import ghidra.program.model.lang.*;
import ghidra.program.model.symbol.*;
import ghidra.app.cmd.disassemble.ArmDisassembleCommand;
import ghidra.app.cmd.function.CreateFunctionCmd;
import java.io.*;
import java.math.BigInteger;
import java.util.*;

public class TS17Setup extends GhidraScript {
    long XIP = 0x10000000L;  // set from the imported block in run()

    MemoryBlock uninit(String name, long start, long len, boolean w, boolean x, boolean vol) throws Exception {
        Memory mem = currentProgram.getMemory();
        MemoryBlock b = mem.createUninitializedBlock(name, toAddr(start), len, false);
        b.setRead(true); b.setWrite(w); b.setExecute(x); b.setVolatile(vol);
        return b;
    }

    void seed(long target, String name) throws Exception {
        Address a = toAddr(target);
        if (getFunctionAt(a) != null) return;
        new ArmDisassembleCommand(a, null, true).applyTo(currentProgram, monitor);
        new CreateFunctionCmd(a).applyTo(currentProgram, monitor);
        if (name != null) createLabel(a, name, true, SourceType.IMPORTED);
    }

    public void run() throws Exception {
        Memory mem = currentProgram.getMemory();
        XIP = currentProgram.getMinAddress().getOffset();
        MemoryBlock xip = mem.getBlock(toAddr(XIP));
        xip.setName("xip"); xip.setWrite(false); xip.setExecute(true);
        long xipLen = xip.getSize();

        String[] args = getScriptArgs();
        if (args.length > 0 && new File(args[0]).isFile()) {
            try (InputStream in = new FileInputStream(args[0])) {
                MemoryBlock rom = mem.createInitializedBlock("bootrom", toAddr(0), in, new File(args[0]).length(), monitor, false);
                rom.setRead(true); rom.setWrite(false); rom.setExecute(true);
            }
        }
        uninit("sram", 0x01000000L, 0x00140000L, true, true, false);   // SRAM incl. DSP mailbox 0x0106a000, BTC 0x01100000
        uninit("psram", 0x18000000L, 0x00400000L, true, false, false); // GUESS: 4 MiB PSRAM
        uninit("periph", 0x40000000L, 0x00100000L, true, false, true);
        uninit("scs", 0xE000E000L, 0x1000L, true, false, true);

        Register tmode = currentProgram.getRegister("TMode");
        currentProgram.getProgramContext().setValue(tmode, xip.getStart(), xip.getEnd(), BigInteger.ONE);
        if (mem.getBlock(toAddr(0)) != null) {
            MemoryBlock rom = mem.getBlock(toAddr(0));
            currentProgram.getProgramContext().setValue(tmode, rom.getStart(), rom.getEnd(), BigInteger.ONE);
        }

        // vector table: 16 system + up to 112 external entries
        String[] sys = {"__initial_sp","Reset","NMI","HardFault","MemManage","BusFault","UsageFault",
                        null,null,null,null,"SVCall","DebugMon",null,"PendSV","SysTick"};
        int seeded = 0;
        for (int i = 0; i < 128; i++) {
            long v = mem.getInt(toAddr(XIP + 4 * i)) & 0xffffffffL;
            Address slot = toAddr(XIP + 4 * i);
            createDWord(slot);
            if (i == 0) { createLabel(slot, "vt_initial_sp", true); continue; }
            if ((v & 1) == 0 || v < XIP || v >= XIP + xipLen) continue;
            String n = i < 16 ? sys[i] : String.format("irq%d", i - 16);
            if (n == null) n = String.format("vec%d", i);
            seed(v & ~1L, n + "_handler");
            seeded++;
        }
        println("vector seeds: " + seeded);

        // pointer scan: aligned words -> odd target inside XIP whose first halfword is a PUSH
        int ptrSeeds = 0;
        byte[] img = new byte[(int) xipLen];
        mem.getBytes(xip.getStart(), img);
        TreeSet<Long> targets = new TreeSet<>();
        for (int off = 0; off + 4 <= img.length; off += 4) {
            long w = (img[off] & 0xffL) | (img[off + 1] & 0xffL) << 8 | (img[off + 2] & 0xffL) << 16 | (img[off + 3] & 0xffL) << 24;
            if ((w & 1) == 0 || w < XIP || w >= XIP + xipLen) continue;
            int t = (int) ((w & ~1L) - XIP);
            if (t + 4 > img.length) continue;
            int h = (img[t] & 0xff) | (img[t + 1] & 0xff) << 8;
            boolean push16 = (h & 0xff00) == 0xb500 || (h & 0xfe00) == 0xb400 && (h & 0xff) != 0;
            boolean push32 = h == 0xe92d;
            if (push16 || push32) targets.add(w & ~1L);
        }
        for (long t : targets) { monitor.checkCancelled(); seed(t, null); ptrSeeds++; }
        println("pointer seeds: " + ptrSeeds);
    }
}
