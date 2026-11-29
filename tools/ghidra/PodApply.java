// Apply the analysis of tools/sigs.py to the Ghidra program:
//   FUNC   custom stack-parameter signatures (16-bit int ABI of Lattice -w)
//   CALL   call overrides for calls through ALV thunks (jsr x(a4))
//   LIBFN  fake functions for AmigaOS library LVOs, register parameters
//   LIBCALL call overrides for jsr -n(a6)
//   GLOBAL library base pointers
// arg: path of build/ghidra_apply.txt
//@category POD
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.*;
import ghidra.program.model.data.*;
import ghidra.program.model.lang.*;
import ghidra.program.model.listing.*;
import ghidra.program.model.mem.*;
import ghidra.program.model.symbol.*;
import java.nio.file.*;
import java.util.*;

public class PodApply extends GhidraScript {
    AddressSpace sp;
    Address A(String s) { return sp.getAddress(Long.decode(s)); }

    DataType dt(int size) {
        switch (size) {
            case 1: return CharDataType.dataType;
            case 2: return ShortDataType.dataType;
            case 4: return LongDataType.dataType;
            default: return VoidDataType.dataType;
        }
    }

    @Override
    public void run() throws Exception {
        sp = currentProgram.getAddressFactory().getDefaultAddressSpace();
        List<String> lines = Files.readAllLines(Paths.get(getScriptArgs()[0]));
        Memory mem = currentProgram.getMemory();
        // block for fake library entry points
        Address lb = sp.getAddress(0x200000);
        if (mem.getBlock(lb) == null) {
            MemoryBlock b = mem.createInitializedBlock("AMIGALIBS", lb, 0x5000, (byte) 0, monitor, false);
            byte[] rts = new byte[0x5000];
            for (int i = 0; i < rts.length; i += 2) { rts[i] = 0x4e; rts[i + 1] = 0x75; }
            mem.setBytes(lb, rts);
            b.setExecute(true);
        }
        ReferenceManager rm = currentProgram.getReferenceManager();
        int nf = 0, nc = 0, nl = 0;
        for (String line : lines) {
            String[] f = line.trim().split("\\s+");
            if (f.length < 2) continue;
            try {
            switch (f[0]) {
            case "FUNC": {
                Address a = A(f[1]);
                Function fn = getFunctionAt(a);
                if (fn == null) { disassemble(a); fn = createFunction(a, f[2]); }
                if (fn == null) break;
                fn.setName(f[2], SourceType.USER_DEFINED);
                int ret = Integer.parseInt(f[3]);
                List<Variable> ps = new ArrayList<>();
                int off = 4;
                boolean va = false;
                for (int i = 4; i < f.length; i++) {
                    if (f[i].equals("...")) { va = true; continue; }
                    boolean ptr = f[i].endsWith("p");
                    int sz = Integer.parseInt(f[i].replace("p", ""));
                    ps.add(new ParameterImpl("p" + (i - 3), ptr ? new PointerDataType() : dt(sz), new VariableStorage(currentProgram, off, sz), currentProgram));
                    off += sz;
                }
                ReturnParameterImpl rp;
                if (ret == 0) rp = new ReturnParameterImpl(VoidDataType.dataType, VariableStorage.VOID_STORAGE, currentProgram);
                else {
                    Register r = currentProgram.getRegister(ret == 1 ? "D0b" : ret == 2 ? "D0w" : "D0");
                    rp = new ReturnParameterImpl(dt(ret), new VariableStorage(currentProgram, r), currentProgram);
                }
                fn.updateFunction(null, rp, ps, Function.FunctionUpdateType.CUSTOM_STORAGE, true, SourceType.USER_DEFINED);
                fn.setVarArgs(va);
                nf++;
                break;
            }
            case "ALV": {
                Address a = A(f[1]), t = A(f[2]);
                mem.getBlock(a).setExecute(true);
                clearListing(a, a.add(5));
                disassemble(a);
                Function fn = getFunctionAt(a);
                if (fn == null) fn = createFunction(a, null);
                Function tf = getFunctionAt(t);
                if (fn != null && tf != null) {
                    fn.setThunkedFunction(tf);
                }
                break;
            }
            case "JTAB": {
                // switch table recovered by tools/disasm.py
                Address j = A(f[1]);
                Function fn = getFunctionContaining(j);
                if (fn == null) break;
                ArrayList<Address> tg = new ArrayList<>();
                for (int i = 2; i < f.length; i++) {
                    Address t = A(f[i]);
                    tg.add(t);
                    rm.addMemoryReference(j, t, RefType.COMPUTED_JUMP, SourceType.USER_DEFINED, 0);
                    disassemble(t);
                }
                new ghidra.program.model.pcode.JumpTable(j, tg, true, 0).writeOverride(fn);
                break;
            }
            case "CALL": case "LIBCALL": {
                Address from = A(f[1]), to = A(f[2]);
                for (Reference r : rm.getReferencesFrom(from)) rm.delete(r);
                Reference nr = rm.addMemoryReference(from, to, RefType.CALL_OVERRIDE_UNCONDITIONAL, SourceType.USER_DEFINED, 0);
                rm.setPrimary(nr, true);
                nc++;
                break;
            }
            case "LIBFN": {
                Address a = A(f[1]);
                disassemble(a);
                Function fn = getFunctionAt(a);
                if (fn == null) fn = createFunction(a, f[2]);
                fn.setName(f[2], SourceType.USER_DEFINED);
                List<Variable> ps = new ArrayList<>();
                for (int i = 5; i < f.length; i++) {
                    String[] rn = f[i].split(":");
                    Register r = currentProgram.getRegister(rn[0].toUpperCase());
                    ps.add(new ParameterImpl(rn[1], LongDataType.dataType, new VariableStorage(currentProgram, r), currentProgram));
                }
                ReturnParameterImpl rp = new ReturnParameterImpl(LongDataType.dataType,
                    new VariableStorage(currentProgram, currentProgram.getRegister("D0")), currentProgram);
                fn.updateFunction(null, rp, ps, Function.FunctionUpdateType.CUSTOM_STORAGE, true, SourceType.USER_DEFINED);
                nl++;
                break;
            }
            case "GLOBAL": {
                Address a = A(f[1]);
                createLabel(a, f[2], true, SourceType.USER_DEFINED);
                clearListing(a, a.add(3));
                createData(a, PointerDataType.dataType);
                break;
            }
            }
            } catch (Exception e) { println("ERR " + line + " : " + e); }
        }
        println("applied FUNC " + nf + " overrides " + nc + " LIBFN " + nl);
    }
}
