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

    HashMap<String, StructureDataType> structs = new HashMap<>();

    DataType tdt(String t) {
        int ptr = 0;
        while (t.endsWith("*")) { ptr++; t = t.substring(0, t.length() - 1); }
        DataType b;
        switch (t) {
            case "UBYTE": b = ByteDataType.dataType; break;
            case "BYTE": b = SignedByteDataType.dataType; break;
            case "char": b = CharDataType.dataType; break;
            case "UWORD": b = UnsignedShortDataType.dataType; break;
            case "WORD": b = ShortDataType.dataType; break;
            case "ULONG": b = UnsignedLongDataType.dataType; break;
            case "LONG": b = LongDataType.dataType; break;
            case "void": b = VoidDataType.dataType; break;
            default:
                b = structs.get(t);
                if (b == null) b = ByteDataType.dataType;
        }
        for (int i = 0; i < ptr; i++) b = new PointerDataType(b);
        return b;
    }

    void applyTypes(List<String> lines) throws Exception {
        DataTypeManager dtm = currentProgram.getDataTypeManager();
        // structs first (pointer members may refer to any struct)
        for (String line : lines) {
            String[] f = line.trim().split("\\s+");
            if (f.length >= 3 && f[0].equals("STRUCT")) {
                structs.put(f[1], new StructureDataType(f[1], Integer.parseInt(f[2])));
            }
        }
        for (String line : lines) {
            String[] f = line.trim().split("\\s+");
            if (f.length >= 6 && f[0].equals("FIELD")) {
                StructureDataType sd = structs.get(f[1]);
                int off = Integer.parseInt(f[2]);
                int cnt = Integer.parseInt(f[4]);
                DataType ft = tdt(f[3]);
                if (cnt > 1) ft = new ArrayDataType(ft, cnt, ft.getLength());
                sd.replaceAtOffset(off, ft, ft.getLength(), f[5], null);
            }
        }
        HashMap<String, DataType> added = new HashMap<>();
        for (Map.Entry<String, StructureDataType> e : structs.entrySet()) {
            added.put(e.getKey(), dtm.addDataType(e.getValue(), DataTypeConflictHandler.REPLACE_HANDLER));
        }
        // use the resolved (managed) structs from now on
        for (Map.Entry<String, DataType> e : added.entrySet()) structs.put(e.getKey(), (StructureDataType) null);
        HashMap<String, DataType> managed = added;
        int ng = 0, np = 0;
        for (String line : lines) {
            String[] f = line.trim().split("\\s+");
            try {
            if (f.length >= 3 && f[0].equals("LABEL")) {
                createLabel(A(f[1]), f[2], true, SourceType.USER_DEFINED);
            } else if (f.length >= 3 && f[0].equals("GTYPE")) {
                String ts = f[2];
                int n = 0;
                if (ts.endsWith("]")) {
                    n = Integer.parseInt(ts.substring(ts.indexOf('[') + 1, ts.length() - 1));
                    ts = ts.substring(0, ts.indexOf('['));
                }
                DataType t = mtdt(ts, managed);
                if (n > 0) t = new ArrayDataType(t, n, t.getLength());
                Address a = A(f[1]);
                clearListing(a, a.add(Math.max(t.getLength(), 1) - 1));
                createData(a, t);
                ng++;
            } else if (f.length >= 4 && f[0].equals("PTYPE")) {
                Function fn = getFunctionAt(A(f[1]));
                if (fn == null) continue;
                int idx = Integer.parseInt(f[2]);
                if (idx < fn.getParameterCount()) {
                    Parameter prm = fn.getParameter(idx);
                    DataType t = mtdt(f[3], managed);
                    if (t.getLength() == prm.getLength()) { prm.setDataType(t, SourceType.USER_DEFINED); np++; }
                }
            }
            } catch (Exception e) { println("ERR " + line + " : " + e); }
        }
        println("types: structs " + managed.size() + " globals " + ng + " params " + np);
    }

    DataType mtdt(String t, HashMap<String, DataType> managed) {
        int ptr = 0;
        while (t.endsWith("*")) { ptr++; t = t.substring(0, t.length() - 1); }
        DataType b = managed.get(t);
        if (b == null) b = tdt(t);
        for (int i = 0; i < ptr; i++) b = new PointerDataType(b);
        return b;
    }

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
        List<String> tlines = getScriptArgs().length > 1 && Files.exists(Paths.get(getScriptArgs()[1]))
            ? Files.readAllLines(Paths.get(getScriptArgs()[1])) : new ArrayList<String>();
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
        applyTypes(tlines);
    }
}
