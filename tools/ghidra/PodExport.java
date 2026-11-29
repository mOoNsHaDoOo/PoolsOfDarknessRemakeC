// Ghidra post-analysis export: functions, bodies, instruction starts and
// (optionally) decompiled C.  args: OUTDIR [decompile]
//@category POD
import ghidra.app.script.GhidraScript;
import ghidra.app.decompiler.*;
import ghidra.program.model.address.*;
import ghidra.program.model.listing.*;
import java.io.*;
import java.util.*;

public class PodExport extends GhidraScript {
    @Override
    public void run() throws Exception {
        String[] args = getScriptArgs();
        File out = new File(args[0]);
        out.mkdirs();
        boolean dec = args.length > 1 && args[1].equals("decompile");
        Listing lst = currentProgram.getListing();
        try (PrintWriter fw = new PrintWriter(new File(out, "functions.txt"))) {
            for (Function f : lst.getFunctions(true)) {
                StringBuilder sb = new StringBuilder();
                sb.append(String.format("0x%x %s", f.getEntryPoint().getOffset(), f.getName()));
                for (AddressRange r : f.getBody()) {
                    sb.append(String.format(" 0x%x-0x%x", r.getMinAddress().getOffset(), r.getMaxAddress().getOffset()));
                }
                fw.println(sb);
            }
        }
        try (PrintWriter iw = new PrintWriter(new File(out, "insns.txt"))) {
            InstructionIterator it = lst.getInstructions(true);
            while (it.hasNext()) {
                Instruction i = it.next();
                iw.println(String.format("0x%x %d %s", i.getAddress().getOffset(), i.getLength(), i.toString()));
            }
        }
        try (PrintWriter gw = new PrintWriter(new File(out, "globals.txt"))) {
            DataIterator it = lst.getDefinedData(true);
            while (it.hasNext()) {
                Data d = it.next();
                gw.println(String.format("0x%x %d %s", d.getAddress().getOffset(), d.getLength(),
                    d.getDataType().getDisplayName().replace(' ', '_')));
            }
        }
        if (!dec) return;
        DecompInterface di = new DecompInterface();
        DecompileOptions opt = new DecompileOptions();
        di.setOptions(opt);
        di.toggleCCode(true);
        di.openProgram(currentProgram);
        File cdir = new File(out, "c");
        cdir.mkdirs();
        int n = 0, bad = 0;
        for (Function f : lst.getFunctions(true)) {
            DecompileResults r = di.decompileFunction(f, 120, monitor);
            String name = String.format("%05x.c", f.getEntryPoint().getOffset());
            try (PrintWriter cw = new PrintWriter(new File(cdir, name))) {
                if (r != null && r.decompileCompleted()) {
                    cw.print(r.getDecompiledFunction().getC());
                    n++;
                    ghidra.program.model.pcode.HighFunction hf = r.getHighFunction();
                    if (hf != null) {
                        try (PrintWriter gw = new PrintWriter(new File(cdir, String.format("%05x.g", f.getEntryPoint().getOffset())))) {
                            Iterator<ghidra.program.model.pcode.HighSymbol> it = hf.getGlobalSymbolMap().getSymbols();
                            while (it.hasNext()) {
                                ghidra.program.model.pcode.HighSymbol hs = it.next();
                                Address ga = hs.getStorage().getMinAddress();
                                if (ga == null) continue;
                                gw.println(String.format("0x%x|%s|%d|%s", ga.getOffset(), hs.getDataType().getDisplayName(),
                                    hs.getDataType().getLength(), hs.getName()));
                            }
                        }
                    }
                } else {
                    cw.println("/* decompilation failed: " + (r == null ? "null" : r.getErrorMessage()) + " */");
                    bad++;
                }
            }
        }
        println("decompiled " + n + " failed " + bad);
    }
}
