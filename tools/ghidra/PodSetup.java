// Ghidra pre-analysis script for Pools of Darkness (flat relocated image).
// Splits CODE / DATA / BSS blocks, sets A4 = $77FFE (Lattice small-data
// base) over the code, names the ALV thunks and optionally seeds function
// entry points from a list file (argument 1: path or "none").
//@category POD
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.*;
import ghidra.program.model.mem.*;
import ghidra.program.model.lang.*;
import ghidra.program.model.listing.*;
import ghidra.program.model.symbol.*;
import java.math.BigInteger;
import java.nio.file.*;
import java.util.*;

public class PodSetup extends GhidraScript {
    @Override
    public void run() throws Exception {
        String[] args = getScriptArgs();
        Memory mem = currentProgram.getMemory();
        AddressSpace sp = currentProgram.getAddressFactory().getDefaultAddressSpace();
        MemoryBlock b = mem.getBlock(sp.getAddress(0x10000));
        mem.split(b, sp.getAddress(0x5d2e0));
        MemoryBlock gap = mem.getBlock(sp.getAddress(0x5d2e0));
        mem.split(gap, sp.getAddress(0x70000));
        MemoryBlock data = mem.getBlock(sp.getAddress(0x70000));
        mem.split(data, sp.getAddress(0x80000));
        MemoryBlock code = mem.getBlock(sp.getAddress(0x10000));
        code.setName("CODE"); code.setExecute(true); code.setWrite(false);
        mem.getBlock(sp.getAddress(0x5d2e0)).setName("GAP");
        mem.getBlock(sp.getAddress(0x5d2e0)).setExecute(false);
        data = mem.getBlock(sp.getAddress(0x70000));
        data.setName("DATA"); data.setExecute(false); data.setWrite(true);
        mem.getBlock(sp.getAddress(0x80000)).setName("BSS");
        mem.getBlock(sp.getAddress(0x80000)).setExecute(false);

        ProgramContext ctx = currentProgram.getProgramContext();
        Register a4 = ctx.getRegister("A4");
        ctx.setValue(a4, sp.getAddress(0x10000), sp.getAddress(0x5d2df), BigInteger.valueOf(0x77ffe));

        SymbolTable st = currentProgram.getSymbolTable();
        st.createLabel(sp.getAddress(0x10000), "entry", SourceType.USER_DEFINED);
        currentProgram.getSymbolTable().addExternalEntryPoint(sp.getAddress(0x10000));
        createFunction(sp.getAddress(0x10000), "entry");
        st.createLabel(sp.getAddress(0x77ffe), "_LinkerDB", SourceType.USER_DEFINED);

        if (args.length > 0 && !args[0].equals("none")) {
            int n = 0;
            for (String line : Files.readAllLines(Paths.get(args[0]))) {
                line = line.trim();
                if (line.isEmpty()) continue;
                String[] f = line.split("\\s+");
                Address a = sp.getAddress(Long.decode(f[0]));
                String name = f.length > 1 ? f[1] : null;
                disassemble(a);
                Function fn = createFunction(a, name);
                if (fn == null) fn = getFunctionAt(a);
                if (fn != null && name != null) fn.setName(name, SourceType.USER_DEFINED);
                n++;
            }
            println("seeded functions: " + n);
        }
    }
}
