// Export the analysed program for grep-driven study:
//   <out>/functions.tsv  address, name, size, callers, callees
//   <out>/decomp.c        every function's pseudocode, each headed "//@ <addr> <name>"
// Script args: output directory, optional per-function timeout seconds (default 60).
//@category TS17
import ghidra.app.script.GhidraScript;
import ghidra.app.decompiler.*;
import ghidra.program.model.listing.*;
import ghidra.util.task.TaskMonitor;
import java.io.*;
import java.util.*;

public class TS17Export extends GhidraScript {
    public void run() throws Exception {
        String[] args = getScriptArgs();
        File out = new File(args[0]);
        out.mkdirs();
        int timeout = args.length > 1 ? Integer.parseInt(args[1]) : 60;

        List<Function> fns = new ArrayList<>();
        for (Function f : currentProgram.getFunctionManager().getFunctions(true)) fns.add(f);

        try (PrintWriter tsv = new PrintWriter(new FileWriter(new File(out, "functions.tsv")))) {
            tsv.println("address\tname\tbytes\tcallers\tcallees");
            for (Function f : fns)
                tsv.printf("%s\t%s\t%d\t%d\t%d%n", f.getEntryPoint(), f.getName(), f.getBody().getNumAddresses(),
                        f.getCallingFunctions(TaskMonitor.DUMMY).size(), f.getCalledFunctions(TaskMonitor.DUMMY).size());
        }
        println("functions: " + fns.size());

        DecompInterface d = new DecompInterface();
        DecompileOptions opt = new DecompileOptions();
        d.setOptions(opt);
        d.toggleCCode(true);
        d.toggleSyntaxTree(false);
        d.setSimplificationStyle("decompile");
        d.openProgram(currentProgram);
        int ok = 0, bad = 0;
        try (PrintWriter c = new PrintWriter(new BufferedWriter(new FileWriter(new File(out, "decomp.c"))))) {
            for (Function f : fns) {
                monitor.checkCancelled();
                c.printf("//@ %s %s%n", f.getEntryPoint(), f.getName());
                DecompileResults r = d.decompileFunction(f, timeout, monitor);
                if (r != null && r.decompileCompleted() && r.getDecompiledFunction() != null) {
                    c.println(r.getDecompiledFunction().getC());
                    ok++;
                } else {
                    c.printf("// decompile failed: %s%n%n", r == null ? "null" : r.getErrorMessage());
                    bad++;
                }
                if ((ok + bad) % 500 == 0) println(String.format("decompiled %d/%d", ok + bad, fns.size()));
            }
        }
        d.dispose();
        println(String.format("decompiled ok=%d failed=%d", ok, bad));
    }
}
