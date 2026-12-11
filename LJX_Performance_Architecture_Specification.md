# LJX: High-Performance Lua VM

## Unified Architecture and Implementation Specification

**DESIGN BASELINE / LJX-ARCH-001 / VERSION 1.1**

A performance-first Lua 5.1-compatible implementation built around a register VM, a strict no-source-level-goto interpreter design, adaptive quickening and superinstructions, baseline native basic-block compilation, an optimizing tracing JIT, typed SSA/effect IR, direct native code generation, and a non-moving generational runtime.

**Primary implementation:** C23 + architecture-specific assembly

**Primary target:** x86-64

**Secondary target:** AArch64

**Fallback:** portable C23 switch interpreter and runtime

**Compatibility baseline:** Lua 5.1.5 language and C API behavior

**Interpreter constraint:** no source-level `goto`, no computed-goto extension, and no function-pointer handler dispatch

**DESIGN PRINCIPLE**

> **Do the least machine work necessary to preserve the language semantics, and prove every performance claim with representative measurements.**

**Status:** Proposed baseline architecture. Decisions marked FROZEN define the implementation contract; deferred items are isolated behind explicit interfaces.

This document is a design specification, not a claim that the system has been implemented or benchmarked.

# Document Control

| **Field**                       | **Value**                                                          |
|---------------------------------|--------------------------------------------------------------------|
| Document identifier             | LJX-ARCH-001                                                       |
| Version                         | 1.1 - no-goto interpreter and adaptive execution redesign          |
| Status                          | Architecture baseline for iterative implementation                 |
| Working project name            | LJX                                                                |
| Source baseline                 | LJX architecture v1.0 plus the v1.1 interpreter and execution-tier redesign |
| Normative language              | MUST / MUST NOT / SHOULD / SHOULD NOT / MAY                        |
| Primary objective               | Maximum measured execution performance without semantic compromise |
| Primary implementation language | ISO C23                                                            |
| Native code                     | Hand-written assembly and JIT-emitted machine code                 |

## How to read this specification

A requirement containing MUST or MUST NOT is part of the architecture contract. SHOULD and SHOULD NOT express the default engineering choice; deviations require a recorded rationale and measurements. MAY identifies an optional capability. Performance techniques are hypotheses until validated on the target CPU and workload.

The document is intentionally explicit where the source proposal was only suggestive. A single architecture must define representation, state transitions, invalidation, ownership, and failure behavior, not merely list desirable optimizations.

### Revision history

| Version | Change |
|---|---|
| 1.0 | Initial consolidated architecture baseline. |
| 1.1 | Replaced the computed-goto/direct-threaded interpreter proposal with a no-source-goto dispatch contract; added adaptive execution plans, generated superinstructions, baseline native basic-block compilation, and a revised Tier 1 / Tier 2 execution policy. |

# Table of Contents

- 1\. Executive Summary and Design Goals

- 2\. Compatibility Contract and Non-Goals

- 3\. System Architecture and Execution Lifecycle

- 4\. Front End, Prototype Format, and Bytecode

- 5\. Runtime Values, Objects, and Stack Model

- 6\. Interpreter and VM Calling Convention

- 7\. Hotness Detection and Tiered Native Compilation

- 8\. Trace Recording, Guards, Snapshots, and Deoptimization

- 9\. Intermediate Representation and Effect Model

- 10\. Optimization Pipeline

- 11\. Native Backends and Machine-Code Generation

- 12\. Tables, Strings, and Built-in Operations

- 13\. Allocation and Garbage Collection

- 14\. Calls, Closures, Coroutines, Errors, and Debugging

- 15\. C API and Optional FFI

- 16\. Code Cache, Linking, and Executable Memory

- 17\. CPU-Specific Performance Engineering

- 18\. Concurrency and State Isolation

- 19\. Build, Tooling, and Repository Architecture

- 20\. Correctness, Security, and Verification

- 21\. Benchmarking and Performance Acceptance

- 22\. Implementation Roadmap and Dependency Graph

- 23\. Risks and Mitigations

- 24\. Frozen Decisions and Deferred Extensions

- Appendix A. Core Data Structures

- Appendix B. Bytecode and IR Opcode Families

- Appendix C. Trace Compilation and Exit Protocols

- Appendix D. Release Gates and Definition of Done

- Appendix E. Reference Material and Terminology

# 1. Executive Summary and Design Goals

LJX is a new Lua implementation whose performance strategy is split across three execution regimes: a low-overhead interpreter for cold code, a low-latency baseline native compiler for moderately hot code, and an optimizing tracing JIT for paths that remain hot long enough to repay deeper optimization. The interpreter is designed around standard C23 `switch` dispatch and architecture-specific assembly table dispatch. Source-level `goto`, GNU computed-goto extensions, label-as-value dispatch, and function-pointer handler calls are prohibited in the interpreter.

The largest performance objective is to reduce the amount of interpretation. The interpreter must start quickly and remain competitive, but warm code should move to native basic blocks, and persistently hot loops should move to optimized traces. The system therefore treats quickening and superinstructions as ways to reduce dispatch while code is still interpreted, not as substitutes for native compilation.

## 1.1 Core identity

| Layer | Responsibility | Implementation |
|---|---|---|
| Front end | Parse Lua 5.1 source, emit and validate portable prototype structures | C23 |
| Cold execution | Portable switch interpreter and native opcode-table interpreter | C23; x86-64/AArch64 assembly |
| Adaptive execution | Predecoded blocks, quickening, inline caches, generated superinstructions | C23 + generated metadata/handlers |
| Warm execution | Low-latency native compilation of hot basic blocks and block-edge chaining | C23 compiler pipeline + native code emission |
| Hot execution | Trace recording, specialization, side traces, OSR, deoptimization | C23 orchestration + typed SSA/effect IR |
| Optimization | SSA simplification, effect-aware memory optimization, escape analysis, inlining | C23 |
| Native execution | Register allocation, instruction selection, layout, relocation, code cache | C23 backend + emitted machine code |
| Runtime | Values, objects, tables, strings, allocator, GC, API, errors | C23 + selected assembly helpers |

## 1.2 Primary goals

- Minimize end-to-end execution time across arithmetic, calls, tables, strings, allocation, coroutines, and mixed application workloads.
- Make cold execution competitive without requiring compilation, then remove bytecode dispatch from warm and hot code through baseline block compilation and trace compilation.
- Preserve Lua 5.1.5 language behavior and provide a deliberately scoped Lua 5.1 C API compatibility layer.
- Prohibit source-level `goto` and computed-goto extensions in interpreter code while still allowing ordinary machine-level conditional and indirect branches in generated assembly and native code.
- Use explicit, testable contracts for value representation, object lifetime, bytecode validation, deoptimization, GC roots, native ABI calls, and executable-memory publication.
- Support x86-64 first, AArch64 second, and a portable C23 implementation as semantic reference and fallback.
- Make performance decisions empirical, reproducible, and workload-aware. Reject optimizations that merely improve a narrow microbenchmark while damaging representative programs.

## 1.3 Non-goals for the first production milestone

- Concurrent mutation of a single lua_State from multiple OS threads.
- Compatibility with LuaJIT bytecode or private internal structures.
- A moving garbage collector, speculative concurrent GC, or a shared writable object heap.
- A whole-program ahead-of-time compiler, LLVM dependency in the normal JIT path, or a second language frontend.
- Unrestricted FFI by default. FFI is an optional extension with an explicit trust boundary.
- Guaranteeing a universal “fastest Lua” ranking. That claim cannot be established without a workload and hardware definition.
- Prohibiting machine branches in assembly or generated code. Such branches are necessary to implement control flow; the restriction is specifically against source-level `goto` constructs and computed-goto language extensions in the interpreter.

## 1.4 Performance hierarchy

LJX prioritizes the removal of machine work in this order: (1) compile warm basic blocks and hot loops so they no longer pay per-bytecode interpreter dispatch, (2) fuse frequent bytecode sequences while code remains interpreted, (3) keep proven values unboxed in native code, (4) eliminate redundant table/global lookups with guarded inline caches, (5) inline small hot callees, (6) eliminate allocations through virtualization and scalar replacement, (7) reduce memory dependencies, branch misses, and instruction-cache pressure, and only then (8) tune individual dispatch and instruction sequences. This ordering is intentional: removing a dispatch is generally more valuable than making that dispatch a little cheaper.

## 1.5 Design invariants

- Interpreter, quickened interpreter, baseline native blocks, optimizing traces, and reference execution have identical observable Lua behavior.
- Interpreter C source contains no `goto` statements, GNU label-as-value constructs, or function-pointer handler dispatch.
- Every speculative assumption is represented by a guard, dependency, or invalidation mechanism.
- Every native block exit and every trace guard exit can reconstruct the exact interpreter-visible state at a defined bytecode position.
- Every live GC reference in native execution is discoverable at every safepoint.
- No code-cache region is executed while writable; published code is immutable except through controlled link cells.
- No optimizer may reorder or remove observable effects without a proven semantic justification.
- No performance change is accepted without correctness validation and a statistically meaningful benchmark result.

# 2. Compatibility Contract and Non-Goals

## 2.1 Language semantics

The language baseline is Lua 5.1.5. The parser, compiler, bytecode execution model, libraries, error behavior, metamethod behavior, tables, closures, coroutines, and number model must follow that baseline unless an extension is explicitly enabled. Numeric values use Lua 5.1’s floating-point number model by default; the VM must not silently introduce integer-subtype semantics.

JIT specialization may use machine integers internally only when it proves that the operation is exactly equivalent to the corresponding Lua-number operation for all values reaching that machine path. Overflow, precision-boundary, NaN, infinity, and signed-zero cases must guard or use floating-point fallback.

## 2.2 C API compatibility

LJX exposes the Lua 5.1 C API surface: public headers, documented functions, stack conventions, registry, userdata, metatables, protected calls, coroutines, and library entry points. Binary compatibility is promised only for modules built against the same configured public ABI tuple: platform ABI, calling convention, sizeof(lua_Number), configured integer types, symbol export policy, and build options. The private TValue, GC header, CallInfo, prototype, and table layouts are never ABI.

A compatibility test suite must load independently compiled C modules. The build must publish the ABI tuple in a machine-readable header or generated manifest. No private struct may leak through public headers.

## 2.3 Bytecode compatibility

LJX bytecode is a private, versioned format. It is not Lua 5.1 bytecode and is not LuaJIT bytecode. Source compatibility is the primary interchange contract. Serialized LJX bytecode must carry a format version, endianness marker, feature flags, checksum, and validation metadata; untrusted bytecode is verified before execution.

## 2.4 Number and pointer representation caveat

The fast x86-64/AArch64 build uses 64-bit NaN-boxed TValue values with a constrained heap-pointer representation. Non-tagged IEEE-754 values are stored directly; colliding NaN encodings are canonicalized when boxed. The language contract does not promise preservation of NaN payload bits. If a deployment requires bit-exact NaN payload round-tripping through the public C API, it must select the 16-byte split-tag TValue compatibility profile. This is an explicit build-profile trade-off, not an accidental platform difference.

## 2.5 Extensions

Extensions such as FFI, fast numeric intrinsics, bytecode serialization, profiler APIs, and additional library modules are versioned separately. They must never alter the default Lua 5.1 semantics. Extension availability is discoverable at runtime and compile time.

# 3. System Architecture and Execution Lifecycle

## 3.1 Top-level pipeline

```text
Lua source
    |
    v
Lexer / parser / semantic compiler
    |
    v
Immutable, verified Prototype + mutable per-runtime sidecar
    |
    +------------------------------+
    |                              |
    v                              v
Portable C23 switch VM       x86-64 / AArch64 assembly VM
    |                              |
    +--------------+---------------+
                   |
                   v
        Predecode / block boundaries
                   |
                   v
      Quickening + superinstruction plans
                   |
          hot block / hot loop counters
                   |
          +--------+---------+
          |                  |
          v                  v
    Tier 1 baseline      Tier 2 trace recorder
    block compiler       (hot loops / paths)
          |                  |
          v                  v
    Native block code     Typed trace SSA + effect SSA
    + block link cells         |
          |                    v
          |              Optimizing compiler
          |                    |
          +---------+----------+
                    |
                    v
           W^X code cache + immutable code bodies
                    |
                    v
          Native block / optimized trace execution
                    |
             guard or block exit
                    |
                    v
          snapshot / frame-state reconstruction
                    |
                    v
          interpreter / baseline block / side trace
```

## 3.2 Execution states

| State | Meaning | Allowed transition |
|---|---|---|
| INTERPRETING | Prototype runs in portable switch or native assembly interpreter | Quickening, Tier 1 compilation, or Tier 2 recording may begin at safe boundaries |
| QUICKENED | Interpreter uses a prepared sidecar execution plan with specialized/fused operations | Remains interpreted; may transition to Tier 1 or recording |
| TIER1_NATIVE | Baseline native basic blocks execute with bounded compile cost and conservative guards | Hot loops may enter Tier 2 recording; invalidation or code eviction returns to interpreter |
| RECORDING | Tier 2 recorder mirrors execution and VM state at a hot loop/path | Successful loop closure compiles; unsupported behavior aborts to the prior valid tier |
| TIER2_NATIVE | Optimized trace executes with stronger specialization and analysis | Guard exit, invalidation, eviction, or replacement |
| DEOPTIMIZING | A snapshot is materialized into interpreter frames and slots | Resume interpreter or enter a valid baseline block/side trace |
| INVALIDATED | Code assumptions or dependencies are no longer valid | Unlink, retire after quiescence, and fall back to a valid lower tier |

## 3.3 Ownership boundaries

- Prototype metadata is immutable after validation. Mutable hotness counters, inline caches, quickening plans, block links, trace links, and profiling state live in per-prototype sidecars.
- A lua_State and its coroutines are owned by one OS thread at a time. Moving a state between threads requires a stop-the-world handoff with no active native frames.
- The global process runtime owns immutable opcode metadata and architecture feature descriptors only. Mutable GC, allocator, and JIT state is per state or per state-group.
- Compiled block and trace metadata is owned by the code-cache manager. Native code may refer to constants only through managed constant pools or relocations tracked by that manager.

## 3.4 Fast path and slow path rule

Every frequently executed operation is split into a short fast path and a semantically complete slow path. The fast path may rely only on invariants that are already established or guarded. The slow path owns allocation, resizing, metamethod lookup, error construction, finalizer scheduling, ABI edge cases, and uncommon type combinations. Slow paths must return through explicit status conventions so the interpreter or JIT can restore the correct state.

# 4. Front End, Prototype Format, and Bytecode

## 4.1 Front end

The front end is implemented in C23 and divided into lexer, parser, semantic analysis, register allocator, constant table builder, bytecode emitter, debug-info emitter, and verifier. It must preserve source locations for errors, line hooks, traceback generation, and debug APIs. The compiler should perform local, semantics-preserving simplifications but must not become a second optimizer with behavior that diverges from the trace optimizer.

## 4.2 Prototype object

Prototype (immutable after verification)  
header: format_version, flags, source_id  
frame: num_params, max_stack, vararg_flags, upvalue_count  
code: uint32_t instruction_words\[\]  
constants: TValue\[\] (interned / deduplicated where safe)  
children: Prototype\*\[\]  
upvalue descriptors\[\]  
line_info\[\] / local_info\[\] / source metadata  
checksum + validation summary  
  
PrototypeSidecar (mutable, per runtime)  
loop_hotness\[\] / entry_hotness\[\]  
inline_cache\[\] / trace_entry_cells\[\]  
profiling counters / compilation state

## 4.3 Instruction encoding

The primary instruction word is 32 bits and little-endian in memory for the native runtime. The encoding uses 6 opcode bits, 8 A bits, and two 9-bit B/C fields. The A field addresses the destination or first register. The B/C fields encode a register or an RK operand (constant/register selector plus 8-bit index). ABx and AsBx forms use the combined 18-bit Bx field. Extended operands are carried in explicit EXTRAARG words.

31 26 25 18 17 9 8 0  
+----------------+-----------+-----------+-----------+  
\| opcode (6) \| A (8) \| C (9) \| B (9) \| ABC  
+----------------+-----------+-----------+-----------+  
  
31 26 25 18 17 0  
+----------------+-----------+-----------------------+  
\| opcode (6) \| A (8) \| Bx (18) \| ABx / AsBx  
+----------------+-----------+-----------------------+  
  
RK operand: 1 selector bit + 8-bit index.  
Register range in compatibility bytecode: 0..249.  
Constant indices above the RK range use LOADKX / EXTRAARG.

The 6-bit opcode space permits 64 canonical operations. Fused interpreter operations do not consume public bytecode opcode values and do not rewrite verified bytecode. They are represented in a per-runtime execution-plan sidecar as compact fused-operation IDs and source-PC maps. The plan never stores handler function pointers or raw code addresses in canonical bytecode. This preserves the bytecode contract and avoids pointer-sized direct-threaded streams.

## 4.4 Bytecode instruction families

| **Family**         | **Core operations**                      | **Notes**                                                        |
|--------------------|------------------------------------------|------------------------------------------------------------------|
| Move / load        | MOVE, LOADK, LOADKX, LOADNIL, LOADBOOL   | Constant and register copies; explicit extended constant operand |
| Arithmetic         | ADD, SUB, MUL, DIV, MOD, POW, UNM        | RK operands; strict Lua-number semantics                         |
| Logic / compare    | NOT, EQ, LT, LE, TEST, TESTSET           | Truthiness and comparison semantics remain Lua-defined           |
| Control flow       | JMP, FORPREP, FORLOOP, TFORLOOP          | Validated signed branch offsets and loop metadata                |
| Tables             | NEWTABLE, GETTABLE, SETTABLE, SELF       | Array/hash fast paths plus metamethod fallback                   |
| Globals / upvalues | GETGLOBAL, SETGLOBAL, GETUPVAL, SETUPVAL | Environment and closure semantics preserved                      |
| Calls / returns    | CALL, TAILCALL, RETURN, VARARG           | Fixed and multret counts; dedicated fast paths                   |
| Closures           | CLOSURE, CLOSE                           | Open upvalue capture and close boundaries                        |
| Strings            | CONCAT, LEN                              | String and metamethod handling                                   |
| Generic loop       | TFORCALL, TFORLOOP                       | Iterator call and result convention                              |
| Extension          | EXTRAARG, optional FFI op family         | Extension opcodes are version/feature gated                      |

## 4.5 Bytecode validation

- Validate opcode number, instruction width, auxiliary-word placement, and branch target boundaries.

- Validate every register operand against max_stack and every constant/upvalue/child-prototype index against its owning array.

- Validate call, return, vararg, closure, and loop operand conventions; reject malformed prototypes before execution.

- Validate that all branch targets land on instruction starts, not EXTRAARG payload words.

- Bound stack sizes, code length, constant counts, nesting depth, and debug metadata to prevent resource-exhaustion inputs.

- Use one verifier implementation for loaded bytecode and compiler output; compiler-generated prototypes are still verified in debug and fuzz builds.

## 4.6 Bytecode optimization

The source compiler performs constant folding only when the fold is exactly equivalent under Lua 5.1 numeric and metamethod semantics. It may reuse virtual registers, remove redundant moves, simplify jumps, and choose profitable register placement. It may not fold table or global operations whose behavior depends on runtime metatables or mutable environments. Debug mode can disable transformations that obscure source-level stepping.

## 4.7 Runtime sidecars and quickening

Canonical bytecode and verified Prototype objects remain immutable. All adaptation is held in a per-runtime PrototypeSidecar so that the same prototype can be used by independent states without shared mutable execution data.

The sidecar contains:

- A decoded instruction array with pre-extracted opcode and operands for hot or frequently revisited blocks.
- Basic-block descriptors: start PC, end PC, successor edges, predecessor count, branch targets, and source-PC ranges.
- Inline-cache cells for global, table, method, and call operations.
- Quickening cells with observed operand kinds, guard/dependency versions, miss counts, and a bounded specialization state.
- Fused-operation plans selected from a generated superinstruction catalog.
- Per-block and per-loop hotness counters, baseline block entry cells, Tier 2 trace entry cells, and compilation state.

Quickening state transitions are bounded: `EMPTY -> MONOMORPHIC -> POLYMORPHIC` (a small fixed number of cases) `-> MEGAMORPHIC`. The megamorphic path stops adding cases and uses generic semantics. Every cache entry guards all assumptions needed before raw storage access, including table identity, storage generation, metatable epoch, key type, and environment/prototype dependencies as applicable.

A quickened operation is a semantic specialization, not permission to change Lua behavior. On a guard miss it falls back to the generic operation, updates the profile, and may transition the site toward polymorphic or megamorphic handling. Cache updates are state-local and use a publication protocol appropriate to the VM's single-owner state model.

The execution plan is replaceable at block boundaries. It must retain an exact mapping from each fused operation to the original bytecode PCs so that errors, hooks, trace recording, debug stepping, and deoptimization can recover the canonical instruction position.

# 5. Runtime Values, Objects, and Stack Model

## 5.1 TValue representation

The fast profile stores each stack value in one 64-bit word. Ordinary finite doubles and non-colliding IEEE values are preserved bitwise. Reserved quiet-NaN prefixes encode nil, booleans, light userdata, and heap references. Heap objects are allocated inside a supported low virtual-address range so references fit in the payload. The allocator must fail cleanly or select the portable profile if the required address range cannot be reserved.

typedef uint64_t LJX_TValue;  
  
/\* Conceptual tags; exact bit constants are private ABI. \*/  
enum LJX_Tag { TAG_NIL, TAG_FALSE, TAG_TRUE, TAG_LIGHTPTR,  
TAG_STRING, TAG_TABLE, TAG_LFUNC, TAG_CFUNC,  
TAG_USERDATA, TAG_THREAD, TAG_CDATA };  
  
/\* Heap references encode a constrained canonical pointer payload.  
Numeric NaNs that collide with reserved tag patterns are canonicalized. \*/

A portable split-tag profile stores a 32-bit tag plus 64-bit payload in a 16-byte slot. It is the fallback for targets without a supported pointer cage or for deployments requiring NaN-payload fidelity. The public API is independent of either representation.

## 5.2 Unboxed values in native code

A trace must never repeatedly unbox a value after a successful type guard. The IR type system distinguishes boxed TValue, unboxed f64, exact integer ranges, boolean, pointer-to-object, and virtual object. The register allocator assigns each representation to the correct register class. Boxing occurs only at interpreter-visible stores, API boundaries, object fields, deoptimization materialization, or other observable representation boundaries.

## 5.3 Object header and layouts

GC objects use a compact, aligned common header. Allocation size, age, mark state, remembered-set state, and large-object metadata should live in page metadata or side bitmaps where that reduces per-object overhead. Each object type has a fixed layout descriptor used by the collector, debugger, and verifier.

| **Object**  | **Hot fields**                                                   | **Cold / optional fields**                     |
|-------------|------------------------------------------------------------------|------------------------------------------------|
| String      | hash, byte length, byte payload                                  | intern state, debug/source metadata            |
| Table       | array pointer/inline array, hash control and entries, size/epoch | metatable, weak mode, iteration/debug metadata |
| Lua closure | prototype pointer, upvalue references                            | debug identity / profiling metadata            |
| C closure   | function pointer, upvalue count and values                       | symbol/debug name                              |
| Userdata    | payload length, aligned payload                                  | finalizer state, user values, metatable        |
| Thread      | stack pointer, top, frame array, status                          | debug hook data, suspended call metadata       |
| Prototype   | immutable code/constants/children                                | per-runtime mutable sidecar kept separately    |
| CData       | type descriptor, payload or external pointer                     | finalizer/ownership metadata                   |

## 5.4 Stack and frame model

Each coroutine owns a contiguous TValue stack and a separate CallInfo array. Separating values from frame metadata keeps the value stack dense and minimizes cache pollution during register access. A frame identifies function slot, base slot, top limit, prototype, saved PC, caller frame index, and return continuation. Stack growth is a slow path: it relocates the value array, updates open upvalues and frame offsets, and then reloads cached interpreter pointers.

CoroutineState  
TValue \*stack_base;  
uint32_t stack_capacity;  
uint32_t top_index;  
CallInfo \*frames;  
uint32_t frame_count, frame_capacity;  
OpenUpvalue \*open_upvalues;  
ErrorContext \*error_context;  
  
CallInfo  
uint32_t func_index, base_index, limit_index;  
uint32_t saved_pc;  
uint32_t caller_frame;  
uint32_t continuation_id;  
Prototype \*proto;

## 5.5 Upvalues

Open upvalues refer to stack indices, not raw pointers, so stack relocation remains safe. Open upvalues are ordered by stack location to allow closing a contiguous range efficiently on return or CLOSE. A closed upvalue owns a TValue cell. The JIT may scalar-replace closed or non-escaping captured values only while a snapshot can rematerialize the exact shared-cell semantics.

## 5.6 Alignment and locality

- Use at least 8-byte alignment for TValue and 16-byte alignment for code-cache and selected object payloads.

- Keep the hottest per-coroutine VM fields in a compact state prefix; cold debug and error fields are out-of-line.

- Keep prototype code and constants contiguous where practical; keep mutable sidecars separate so immutable metadata can be shared safely.

- Avoid per-object pointer chains when a compact index or offset is sufficient, but do not add decoding instructions to every hot access without benchmark evidence.

# 6. Interpreter and VM Calling Convention

## 6.1 Execution tiers and division of responsibility

LJX uses four related execution forms. They share one bytecode contract and one set of runtime semantics.

| Tier / form | Purpose | Execution mechanism |
|---|---|---|
| Tier 0 portable | Semantic reference and portable fallback | Standard C23 `switch` loop |
| Tier 0 native | Fast cold-code execution on supported targets | x86-64/AArch64 assembly with opcode-indexed handler table |
| Tier 0 adaptive | Reduce dispatch while code is still interpreted | Predecoded blocks, quickening, inline caches, generated superinstructions |
| Tier 1 | Remove bytecode dispatch for moderately hot code | Baseline native basic-block compiler and block-edge chaining |
| Tier 2 | Maximize sustained hot-loop throughput | Optimizing tracing JIT with SSA, guards, side traces, OSR, and deoptimization |

The portable C23 interpreter is the semantic oracle and mandatory fallback. The assembly interpreter is a target-specific performance implementation, not a separate language implementation. Tier 1 compiles individual hot basic blocks or hot functions with bounded compile cost. Tier 2 specializes paths recorded from actual execution and performs deeper optimization.

## 6.2 No-source-goto contract

The interpreter implementation MUST NOT use:

- C `goto` statements for dispatch or control transfer.
- GNU/Clang label-as-value extensions such as `&&label`.
- Computed-goto dispatch macros or compiler-specific equivalents.
- Function-pointer arrays that invoke one C handler function per bytecode instruction.
- Canonical bytecode streams containing process-specific handler addresses.

The portable interpreter MUST use structured C23 control flow, primarily a `while` loop containing a `switch` over the decoded opcode. A compiler MAY lower that switch to a jump table, a compare/branch sequence, or another equivalent implementation. LJX MUST inspect the generated machine code for each supported compiler and build profile; it MUST NOT assume a particular lowering.

The no-goto rule is a source-language rule. Native assembly and generated machine code necessarily use conditional branches, direct branches, and sometimes indirect branches to implement control flow. An x86-64 `jmp` or AArch64 `br` in the assembly interpreter is not a C `goto` statement. If the requirement is interpreted as forbidding all machine-level branch instructions, an interpreter cannot satisfy it because opcode selection and Lua control flow require control transfer.

## 6.3 Portable C23 switch interpreter

The portable interpreter has a single dispatch loop. Handler bodies for trivial operations execute directly inside their `switch` cases; there is no function-pointer dispatch and no mandatory C function call per bytecode. Semantic helpers are used only for genuine slow paths such as metamethod resolution, allocation, error construction, and C API transitions.

```c
for (;;) {
    const uint32_t word = proto->code[pc++];
    const unsigned opcode = decode_opcode(word);

    switch (opcode) {
    case OP_MOVE: {
        const unsigned a = decode_a(word);
        const unsigned b = decode_b(word);
        regs[a] = regs[b];
        break;
    }
    case OP_LOADK: {
        const unsigned a = decode_a(word);
        const unsigned k = decode_bx(word);
        regs[a] = proto->constants[k];
        break;
    }
    case OP_ADD: {
        const unsigned a = decode_a(word);
        const TValue x = read_rk(vm, decode_b(word));
        const TValue y = read_rk(vm, decode_c(word));
        if (LIKELY(is_number(x) && is_number(y))) {
            regs[a] = make_number(number_value(x) + number_value(y));
        } else if (!slow_add(vm, a, x, y)) {
            return;
        }
        break;
    }
    case OP_GETTABLE: {
        if (!fast_gettable_or_slow(vm, word))
            return;
        break;
    }
    case OP_CALL: {
        if (!perform_call_transition(vm, word))
            return;
        break;
    }
    case OP_RETURN:
        if (perform_return(vm, word))
            return;
        break;
    default:
        vm_raise_invalid_opcode(vm, opcode);
        return;
    }
}
```

The sample uses illustrative helpers for uncommon or complex operations; trivial move/load/arithmetic work remains in the case body. Production handlers decode operands once and keep the common path inline. The build MUST disassemble the switch loop and report whether dispatch became a jump table, a branch tree, or another sequence. It MUST benchmark supported compiler versions and relevant optimization profiles. If a compiler produces poor dispatch code, the native assembly interpreter remains the performance path while the portable switch remains the correctness path.

## 6.4 x86-64 internal VM register convention

| Register | Persistent VM role | ABI note |
|---|---|---|
| R15 | lua_State / current VM state | Callee-saved in SysV AMD64 and Windows x64 |
| R14 | TValue stack base | Callee-saved in both target ABIs |
| R13 | Bytecode PC or decoded-operation PC | Callee-saved in both target ABIs |
| R12 | Current frame base | Callee-saved in both target ABIs |
| RBP | Current stack top / frame limit | Callee-saved; custom unwind metadata required |
| RBX | Opcode dispatch table or decoded-block base | Callee-saved in both target ABIs |

This is an internal VM convention, not the platform C ABI. Entry stubs save and restore nonvolatile registers, maintain required stack alignment, and emit unwind metadata. Slow helpers are called through ABI adapters. Values in volatile XMM registers are not assumed to survive helper calls unless explicitly spilled or preserved. The final register assignment is validated against register pressure and helper-call frequency; the table is a starting contract, not a prohibition against a measured per-ISA variant.

## 6.5 Native opcode-table dispatch

The canonical native interpreter consumes the same compact 32-bit token bytecode as the portable interpreter. It uses an opcode-indexed table of handler entry addresses. It does not place handler addresses in the bytecode stream and does not make a C function call per instruction.

Schematic x86-64 Intel-syntax dispatch:

```asm
.Ldispatch:
    mov     eax, dword ptr [r13]       ; load the complete 32-bit instruction
    mov     edx, eax
    and     edx, 0x3f                  ; six-bit opcode field
    add     r13, 4                     ; advance canonical bytecode PC
    jmp     qword ptr [rbx + rdx*8]    ; indirect branch through handler table
```

Schematic AArch64 dispatch:

```asm
.Ldispatch:
    ldr     w9, [x19], #4              // load word and advance bytecode PC
    and     w10, w9, #0x3f             // extract opcode
    ldr     x11, [x20, x10, lsl #3]  // x20 holds the dispatch-table base
    br      x11
```

Production code must include verified-PC bounds, auxiliary-word handling, hook state, trace hotness, and safe-point checks at defined boundaries. The handler table is generated from the canonical opcode description and verified against the bytecode decoder. Assembly handlers keep common paths small and branch to shared cold paths for uncommon semantics.

The following are experiments, not assumed winners:

- One shared table-dispatch tail after each handler.
- Replicated dispatch tails that give different handlers distinct indirect-branch sites, potentially improving branch prediction at the cost of code size and L1 instruction-cache pressure.
- Predecoded compact operation records that avoid repeated bitfield extraction.
- Target-specific dispatch ordering and handler layout based on observed opcode transition frequencies.

Direct-threaded bytecode containing full handler pointers is NOT the default. It increases instruction-stream size, introduces process-specific addresses and relocation concerns, can increase cache/TLB pressure, and is not guaranteed to outperform token dispatch on current CPUs. It may be evaluated only in an isolated benchmark build if a target-specific profile justifies the complexity. Computed-goto C is not an implementation candidate because it violates the no-goto source constraint.

## 6.6 Handler design

- Decode operands once. Predecoded records may cache register indices, constant references, and branch targets when that reduces work without inflating the hot working set excessively.
- Keep PC, stack base, frame base, top, state, and dispatch base in dedicated registers where the ABI and register pressure permit.
- Use numeric fast paths only when operands are already known to be numbers or a cheap tag check establishes that fact; otherwise use a semantic slow path that preserves conversion, error, and metamethod rules.
- Implement dedicated Lua-to-Lua call, C-call, tail-call, and return paths. Ordinary Lua calls must not funnel through a generic C dispatcher.
- Place predictable common paths linearly. Keep cold error, metamethod, allocator, and uncommon ABI paths out of the hot instruction footprint.
- Keep dispatch handlers leaf-like where possible. Helpers declare clobbers, allocation, raising, yielding, and safepoint properties in the internal helper ABI.
- Measure handler size, fall-through layout, indirect-branch behavior, and front-end stalls. A lower branch-miss count is not sufficient if the code footprint causes more instruction-cache misses.

## 6.7 Quickening and generated superinstructions

The interpreter uses a bounded generated catalog of fused operations. Initial candidates include:

- `GETGLOBAL + CALL`
- `GETTABLE + CALL`
- short `MOVE` chains
- `LOADK + arithmetic`
- comparison + conditional branch
- common numeric-for loop sequences
- common table-read + arithmetic sequences when operand and effect rules permit fusion

A build-time generator derives fused handlers and metadata from declarative opcode descriptions. Runtime profiles select which safe sequences are enabled in each per-state execution plan. The catalog is bounded; arbitrary run-time code generation of interpreter handlers is not required for v1.

A fused operation performs the semantics of its component bytecodes while paying one dispatch for the fused group. The fused operation MUST preserve the exact source-PC map and bytecode-level observation points. When line hooks, instruction-count hooks, single-step debugging, or recording modes require individual instruction visibility, the engine either executes the unfused form or uses internal sub-operation checkpoints that preserve the exact observable order.

Quickening specializes operations such as numeric arithmetic, table access, global access, and calls from observed types and identities. It attaches guard/dependency metadata to the execution plan; it never removes the generic semantic fallback. On a cache miss, the interpreter executes the generic semantics and updates profile state. Polymorphic caches have a small fixed capacity, after which the site becomes megamorphic and stops growing.

Superinstructions are accepted only when the reduction in dispatch and decode cost exceeds their additional code size, register pressure, and instruction-cache cost. The generated catalog has per-target enablement; an operation may be fused on x86-64 but left separate on AArch64 or in the portable build.

## 6.8 Basic-block execution and Tier 1 baseline compilation

The verifier constructs basic-block boundaries from entry points, branch targets, fallthrough edges, exception/error boundaries, and instructions with special control-flow behavior. Each block records its start/end PC, successors, predecessor edges, live-in/live-out register information where available, and source-PC mapping.

While code is interpreted, a block may use a quickened execution plan containing fused operations. When a block or function becomes sufficiently hot, Tier 1 compiles it into native code. Tier 1 is a baseline block compiler, not a second optimizing trace compiler. It is deliberately low latency and performs only bounded local work:

- Decode and lower verified bytecodes into a compact block IR.
- Keep VM frame and stack state in registers according to the native block ABI.
- Use unboxed machine values only where type checks or existing profile facts justify them.
- Inline small, non-allocating semantic helpers when the contract is explicit.
- Use inline-cache guards for stable table/global/call sites and route misses to correct helpers.
- Emit explicit side exits to the interpreter for unsupported or semantically complex operations.
- Emit one native entry per compiled block and patchable link cells for known successor edges.

Native block bodies are immutable after publication. Link cells are the only mutable patch points. A block edge may chain directly to another compiled block through a link cell, avoiding an interpreter dispatch between adjacent compiled blocks. An uncompiled successor returns to the interpreter or uses a verified baseline stub. Compilation is triggered only when expected remaining execution savings exceed compile, code-cache, and invalidation costs.

Tier 1 must preserve exact bytecode PCs at calls, errors, hooks, safepoints, and deoptimization points. It does not perform aggressive loop speculation, deep inlining, or virtual-object construction. Those belong to Tier 2.

## 6.9 Interpreter / native transitions

Transitions occur only at defined safe boundaries: basic-block entries/exits, loop headers/backedges, call entries, trace entries, side exits, and explicit safepoints. The transition stub publishes the interpreter-visible frame state, establishes the target native ABI, and passes a frame/stack descriptor. No native block or trace may assume stale interpreter register contents across a C helper call, stack relocation, coroutine yield, callback, or GC safepoint.

A Tier 2 recording request may re-enter the interpreter at a verified loop header in recording mode. The recorder observes actual operations and state for that recording pass. Failed recording returns to the last valid interpreter or Tier 1 entry without changing program-visible state.

## 6.10 Assembly and dispatch quality gates

Assembly changes require register-preservation tests, stack-alignment tests, unwind tests, disassembly review, instruction-cache footprint review, and benchmark comparison. Every assembly handler has a portable semantic oracle. Assembly is introduced only when it improves a measured critical path.

The dispatch comparison suite includes portable switch dispatch, native shared-tail table dispatch, native replicated-tail table dispatch, compact predecoded operations, and fused execution plans. Computed-goto C is excluded. Full direct-threaded bytecode is an opt-in research variant only, never the default architecture. Results are reported separately for each compiler, ISA, CPU family, workload, and hook/debug configuration.

# 7. Hotness Detection and Tiered Native Compilation

## 7.1 Why tiered native compilation

A single optimizing compiler can lose badly on short-lived programs and can waste CPU compiling paths that do not stay hot. LJX therefore uses a fast baseline block compiler and a more expensive optimizing tracing compiler. The interpreter remains the cold-start engine; quickening and superinstructions reduce dispatch while code is interpreted.

| Tier | Compile policy | Typical optimization budget |
|---|---|---|
| Tier 0 | No native compilation | Switch/table dispatch, predecode, quickening, inline caches, bounded superinstructions, hotness counting |
| Tier 1 | Compile hot basic blocks/functions with low latency | Local type facts, constant folding, local CSE, simple load forwarding, inline-cache guards, linear-scan allocation, block-edge chaining |
| Tier 2 | Compile persistently hot loops and paths from recorded execution | Trace SSA, stronger GVN, loop optimization, selective inlining, devirtualization, escape analysis, scalar replacement, split allocation, profile-guided layout |

Tier 1 removes bytecode dispatch from compiled blocks but does not make broad speculative assumptions. Tier 2 spends more compile time to remove dynamic-language overhead from stable hot paths.

## 7.2 Hotness counters

Counters live in prototype sidecars and are updated at function entries, basic-block entries, loop backedges, and selected hot call sites. Block-entry counts drive Tier 1 compilation. Backedge counts and type/branch profiles drive Tier 2 recording. Counters are saturating and may be sampled or decayed to avoid overflow and permanently hot cold code. The normal interpreter does not perform per-instruction profiling unless a profile-guided fusion or trace recording session explicitly requests it.

## 7.3 Compilation policy

The hotness controller estimates expected remaining executions using recent counter deltas, block/trace size, recording abort history, code-cache pressure, invalidation risk, and compile time. It compiles only when expected saved execution cost exceeds recording and compilation cost. Policies are adaptive per target; thresholds are internal parameters and are not part of the language ABI.

Tier 1 compilation is intentionally cheap and local. Tier 2 compilation is selective and reserved for loops/paths where profiling predicts enough remaining work to amortize recording and optimization.

## 7.4 Trigger types

| Trigger | Action | Guardrail |
|---|---|---|
| Hot basic-block entry | Compile the block in Tier 1 | Require estimated payback; cap code size and compilation rate |
| Hot function entry | Compile a bounded set of frequently executed blocks or the function body | Avoid compiling tiny transient functions without evidence |
| Hot loop backedge | Schedule Tier 2 root-trace recording at the loop header | Abort on unstable shape, unsupported operation, or excessive trace length |
| Repeated Tier 1 guard miss | Update inline cache/profile; consider generic fallback or Tier 2 recording | Do not create unbounded specializations |
| Repeated trace side exit | Record a Tier 2 side trace for the observed path | Bound children per exit and total side-trace tree size |
| Tier 2 profile threshold | Recompile a trace only when additional optimization has predicted payback | Keep valid Tier 1 code available during compilation |
| Code-cache pressure | Evict cold/invalid code or stop new compilation | Never evict code that may still be executing |

## 7.5 Trace topology

A Tier 2 root trace represents a hot loop path and closes when execution returns to the loop header. Side traces attach to root or child exit sites. Trace trees are bounded: a hot exit can gain a small number of specialized children; repeated diversity turns the site megamorphic and routes it through generic execution or Tier 1 code. LJX must avoid an unbounded tree of nearly identical traces.

## 7.6 OSR

On-stack replacement transfers an actively executing interpreter or Tier 1 frame into a Tier 2 compiled loop at a verified loop header. The OSR entry map describes every live register slot, stack value, frame, and continuation. Entry guards validate assumptions not guaranteed by bytecode verification. Failed OSR guards return to the prior valid tier without changing program-visible state.

## 7.7 Recording abort policy

Recording aborts are normal control flow, not fatal compiler errors. Each abort has a reason code and cooldown to prevent repeated expensive attempts at an unsupported loop. The controller distinguishes permanent unsupported operations, transient instability, trace-too-long, recursive growth, excessive side exits, allocation failure, and code-cache pressure.

# 8. Trace Recording, Guards, Snapshots, and Deoptimization

## 8.1 Recorder architecture

The recorder observes one actual execution path. It maps interpreter slots and active frames to SSA values, records effects, tracks constants and types, and records guards for every speculative assumption. The recorder is not allowed to invent semantics. An operation is recorded only when its full behavior can be represented in IR; otherwise recording aborts before an incomplete native trace can be published.

## 8.2 Recorder state

- Current prototype, bytecode PC, loop header, and active frame chain.

- Slot-to-SSA map for every live interpreter frame.

- Current type facts and constant values.

- Effect tokens for stack, tables, globals, upvalues, unknown heap, and foreign memory.

- Guard list and dependency list for metatables, prototypes, call targets, table storage generations, and library versions.

- Snapshot builder state, virtual object graph, and source-PC mapping.

## 8.3 Guard kinds

| **Guard**           | **Protects**                                                             | **Failure behavior**                |
|---------------------|--------------------------------------------------------------------------|-------------------------------------|
| Type guard          | Observed value has required Lua type or refined subtype                  | Exit to matching snapshot           |
| Value guard         | Value equals observed constant or identity                               | Exit; may create side trace         |
| Shape/storage guard | Table identity/layout/storage generation remains compatible              | Exit before direct slot access      |
| Metatable guard     | Relevant metatable and metamethod entry are unchanged                    | Exit to generic metamethod path     |
| Call-target guard   | Closure/native target matches inlined or direct-call assumption          | Exit and use generic call path      |
| Bounds/range guard  | Index, size, or integer range is valid                                   | Exit before unsafe memory operation |
| Epoch guard         | Prototype, library, global environment, or code dependency remains valid | Invalidate or exit                  |

## 8.4 Snapshot model

A snapshot is a compact recipe for rebuilding interpreter-visible state at one precise bytecode boundary. It includes the current frame chain, PC for each materialized frame, live slots, constants, unboxed values, virtual objects, open-upvalue relationships, return continuations, and relevant coroutine state. Snapshots use value references to SSA definitions rather than copying runtime values during compilation.

Snapshots must be validated by a standalone checker in debug builds. The checker verifies that every required stack slot has one reconstruction recipe, every virtual reference points to a valid virtual object, frame nesting is consistent, and every materialized PC is an instruction boundary.

## 8.5 Deoptimization protocol

> **1.** A guard fails before executing the operation that relied on the failed assumption.
>
> **2.** The exit stub selects the immutable snapshot identifier embedded in the trace.
>
> **3.** The deoptimizer spills required machine registers and obtains GC-safe temporary roots.
>
> **4.** It allocates/materializes required objects and reconstructs inlined Lua frames, TValue slots, upvalues, PC values, and return continuations.
>
> **5.** It publishes a valid interpreter frame chain and stack top, then resumes at the recorded bytecode boundary. A validated Tier 1 block may be selected at the next safe transition; the deoptimizer itself never resumes into code whose dependencies are uncertain.
>
> **6.** If an already-compiled side trace matches the new type/path profile, the runtime may enter it at the next safe transition. Otherwise execution continues in the interpreter or a valid baseline block.

## 8.6 Region-local deoptimization

LJX uses frame-aware, region-local deoptimization. It reconstructs only the logical frame region represented by the exit snapshot and its required inlined ancestors; it does not discard unrelated coroutine state or restart an entire VM state. Because native traces can inline multiple Lua frames, the snapshot may need to materialize several logical frames, but the deoptimization scope remains the active trace region.

## 8.7 Virtual objects and scalar replacement

A table, closure, or short-lived buffer may be represented virtually when its identity and contents do not escape to observable code. The optimizer can replace fields with SSA values and eliminate allocation. Any operation that exposes identity, stores the reference into an escaping object, passes it to unknown native code, or observes it through a weak table forces materialization or prevents virtualization. Snapshot recipes must materialize virtual objects in the correct aliasing order.

## 8.8 Side traces

A side trace begins at an exit snapshot and specializes the observed alternate path. It inherits only still-valid facts and dependencies. It cannot inherit a fact invalidated by the guard that caused the exit. Linking to a side trace uses a link cell, not an uncontrolled patch to arbitrary instruction bytes.

# 9. Intermediate Representation and Effect Model

## 9.1 IR design choice

LJX uses two lowering forms with shared opcode semantics and effect descriptors. Tier 1 builds a compact block IR for verified basic blocks; it supports cheap local propagation, local CSE, register assignment, and explicit exits without requiring whole-function optimization. Tier 2 uses a compact, typed, trace-oriented SSA graph with explicit effect and memory dependencies. A hot trace is represented as an ordered sequence of value-producing nodes plus explicit guards, exits, and loop backedges. Region metadata records loop structure, inlined frames, and control dependencies. This gives trace compilation a linear fast path while retaining enough graph structure for global value numbering, loop transforms, and safe effect-aware optimization.

## 9.2 Node representation

IRNode (conceptual)  
opcode uint16  
type uint8  
flags uint8  
op_a, op_b ValueId  
imm uint64 / pooled constant id  
effect_in EffectId  
effect_out EffectId  
snapshot_id SnapshotId or NONE  
source_pc compact source location id  
block_or_region RegionId

The physical in-memory node layout is selected by profiling compiler-cache behavior. IDs are dense indices, not pointers. Variable-sized data lives in side arrays. The design favors compact iteration, stable IDs, and cheap arena allocation; the compiler must not pay general-purpose object allocation cost per IR node.

## 9.3 Value type lattice

| **Type**                  | **Meaning**                                 | **Native forms**                          |
|---------------------------|---------------------------------------------|-------------------------------------------|
| Bottom / dead             | No reachable value or eliminated definition | None                                      |
| Any boxed                 | Unknown Lua value                           | TValue / GPR                              |
| Nil / boolean             | Exact primitive type                        | Immediate or GPR                          |
| Number                    | Lua double semantics                        | f64 / XMM or boxed TValue                 |
| Exact integer range       | Proven exactly representable numeric subset | GPR, with guards and f64 conversion rules |
| String / table / function | Known object category                       | Tagged pointer / unboxed pointer          |
| Userdata / thread / CData | Known runtime object type                   | Tagged pointer / typed pointer            |
| Virtual object            | Non-materialized object with known fields   | SSA tuple / virtual-object descriptor     |

## 9.4 Explicit effects

Every operation that can observe or mutate runtime state carries an effect dependency. LJX avoids a single global “everything changed” token because that would block useful optimization. Effects are partitioned by alias domain: stack slots, table storage, global environment, upvalues, object fields, allocator/GC, foreign memory, and unknown heap. Operations may read or write multiple partitions. Unknown calls conservatively consume and produce the unknown-heap effect and invalidate any facts they may observe.

| **Effect partition** | **Examples**                                        | **Invalidation scope**                                                          |
|----------------------|-----------------------------------------------------|---------------------------------------------------------------------------------|
| STACK                | Frame slots, varargs, return slots                  | Aliasing slots and frame lifetime                                               |
| TABLES               | Array/hash storage, table identity metadata         | Relevant table alias set or conservative table heap                             |
| GLOBALS              | Environment table/global binding                    | Global lookup facts                                                             |
| UPVALUES             | Open/closed captured cells                          | Captured variable loads/stores                                                  |
| OBJECTS              | Userdata and ordinary heap fields                   | Known object field aliases                                                      |
| GC_ALLOC             | Allocation, safepoints, finalizers, weak processing | Object liveness and movable temporary roots; addresses remain stable in this GC |
| FOREIGN              | FFI memory and native side effects                  | All foreign-visible memory not proven disjoint                                  |
| UNKNOWN              | Unknown C call, metamethod, library callback        | All potentially aliased domains                                                 |

## 9.5 Memory SSA

Loads and stores carry memory-version inputs and outputs for their partition. A load may be forwarded only if no intervening write can alias its address. A store may be eliminated only if it is dead with respect to all later observable loads, metamethods, weak references, finalizers, and native observers. Alias classes are conservative by default and refined only by proven table identity, key identity, object layout, or FFI type/region facts.

## 9.6 Control representation

In Tier 1 block IR, every basic block has explicit successor edges and exits carry a bytecode PC plus the VM-state recipe needed to resume interpretation. In Tier 2 trace IR, guards are explicit control-split nodes with an exit snapshot; the hot continuation is the trace’s linear successor. Loop closure is a backedge to the root trace entry, with a loop-carried value map (phi-equivalent inputs). Side exits are explicit outgoing edges. Inlining adds logical frame regions, not separate host-language calls.

## 9.7 IR verification

- Every SSA value has exactly one definition and all uses are dominated by that definition under the trace-region graph.

- Effect tokens are well-formed and all observable operations have the required memory/effect input.

- Guards reference valid snapshots; snapshots reference valid SSA values and virtual objects.

- No native pointer operation lacks required bounds, alignment, type, and lifetime proof or guard.

- Loop-carried values are complete, and backedge types agree with the chosen specialization or explicitly widen.

- All IR operations have defined semantics on NaN, signed zero, overflow, object identity, metamethod, and error paths.

# 10. Optimization Pipeline

## 10.1 Pipeline overview

TIER 1 BLOCK IR / TIER 2 TRACE IR  
-\> canonicalize and verify  
-\> tier-specific type propagation / constant discovery  
-\> local folding / algebraic simplification (strict semantics)  
-\> tier 1: local CSE, inline-cache guards, load forwarding  
-\> tier 2: guard placement, effect-aware GVN, trace simplification  
-\> tier 2: loop analysis / invariant motion / range analysis  
-\> tier 2: builtin expansion and selective call inlining  
-\> tier 2: escape analysis / virtual-object construction  
-\> dead-code and store elimination  
-\> bounds / table-layout check elimination  
-\> target lowering and legalization  
-\> register allocation / spill / rematerialization  
-\> scheduling / layout / emission  
-\> metadata, relocations, stack maps, snapshots, block maps  
-\> verification and publication

## 10.2 Tier 1 baseline block compilation

Tier 1 must have tightly bounded compile time. It lowers verified basic blocks into native code with local type propagation, constant folding, local CSE, cheap inline-cache guards, straightforward load forwarding, direct lowering of common arithmetic and moves, and a fast linear-scan allocator. It may chain compiled successor blocks through link cells. It avoids expensive whole-function escape analysis, speculative inlining cascades, and deep loop transformations. Its goal is to remove bytecode dispatch quickly and predictably.

## 10.3 Tier 2 optimizing trace compilation

Tier 2 is reserved for loops and paths with sustained hotness and stable profiles. It records actual execution, constructs trace SSA, and runs stronger GVN, loop-invariant motion, range analysis, selective inlining, devirtualization, escape analysis, scalar replacement, allocation sinking, more aggressive register splitting, and profile-guided code layout. It may decline to recompile if Tier 1 code already approaches the measured ceiling or if expected remaining execution cannot repay the compile cost.

## 10.4 Constant folding and strict floating point

Default mode preserves Lua-number semantics. Reassociation, reciprocal approximation, contraction to FMA, flush-to-zero assumptions, and fast-math transformations are disabled unless separately proven equivalent or explicitly enabled by a non-default extension mode. Operations that may produce observable signed-zero or NaN differences must remain in the specified order.

## 10.5 Integer specialization

An integer specialization is allowed only for values proven integral and within an exact range. For binary64, integers through the exact range can be represented exactly, but each operation must also prove its result stays within range. Overflow and out-of-range results transfer to a double path. Hardware integer instructions may be used as an implementation detail; the observable value remains a Lua number.

## 10.6 Guard optimization

Guard elimination uses dominance and dependency analysis. A guard can be removed only when another dominating guard proves the same or a stronger fact and no effect has invalidated its dependency. Table identity, metatable, global environment, call target, and prototype-version guards are tracked separately. A guard may be hoisted only if doing so does not change error timing or observable effects.

## 10.7 Inlining

Inlining is profile-guided and bounded by estimated code growth, trace length, frame complexity, recursion depth, and deoptimization cost. Builtins with stable semantics are expanded to IR intrinsics. Lua functions are inlined only when call target and closure assumptions can be guarded and reconstructed. Recursive calls use depth limits or remain calls. C functions are inlined only through explicit intrinsic definitions, never by inspecting arbitrary machine code.

## 10.8 Escape analysis and allocation elimination

Escape analysis classifies an allocation as non-escaping, thread-local/state-local, or escaping to unknown code. Non-escaping tables/closures/buffers can be virtualized; escaping allocations remain materialized. Allocation sinking may delay object construction until the first observable escape. Weak tables, finalizers, object identity comparisons, debug inspection, and native pointers are conservative barriers.

## 10.9 Specialization budget

Each trace has a budget for code size, number of guards, inlined bytecode, virtual objects, snapshots, side exits, and compile time. The optimizer must stop expanding a trace when instruction-cache cost, compile cost, or deoptimization complexity outweighs expected runtime savings. A small native trace is often faster than an enormous “fully optimized” trace.

# 11. Native Backends and Machine-Code Generation

## 11.1 Backend architecture

Tier 1 block IR and Tier 2 trace IR share target-independent opcode semantics, effect descriptors, value representations, and lowering utilities. They have distinct compile-time budgets and metadata requirements.

```text
Tier 1 Block IR / Tier 2 Trace IR
    -> canonicalize and verify
    -> tier-specific type propagation and constant discovery
    -> local folding / algebraic simplification (strict Lua semantics)
    -> Tier 1: local CSE, inline-cache guards, load forwarding
    -> Tier 2: guard placement, effect-aware GVN, trace simplification
    -> Tier 2: loop analysis, invariant motion, range analysis, inlining
    -> Tier 2: escape analysis and virtual-object construction
    -> dead-code / store elimination and bounds-check simplification
    -> target lowering and legalization
    -> register allocation / spills / rematerialization
    -> scheduling, block/trace layout, and code emission
    -> relocations, block maps, snapshots, stack maps, source maps
    -> verification and W^X publication
```

Tier 1 code generation is optimized for compile latency and predictable block execution. Tier 2 code generation is optimized for throughput on recorded hot paths and supports more extensive guard, snapshot, and deoptimization metadata.

## 11.2 Backend policy

The normal JIT path does not depend on LLVM. LJX owns instruction selection, register allocation, code layout, relocation, and runtime metadata so it can optimize for a trace’s actual type/effect profile. LLVM or another compiler may be used in offline experiments as a comparison oracle, not as a required runtime dependency.

## 11.3 Register allocation

Tier 1 uses linear scan with separate GPR, scalar-FP, vector, and special register classes. Tier 2 uses split linear scan with loop-frequency weighting, call-clobber awareness, rematerialization, and live-range splitting. A graph-coloring or PBQP-style allocator may be evaluated later, but is not the initial default because compile-time cost can dominate trace JIT workloads.

- Model fixed-register constraints for division, shifts, ABI arguments, return values, and instruction encodings.

- Prefer caller-saved registers for short-lived values and callee-saved registers only when their save/restore cost is amortized.

- Treat calls, safepoints, and side exits as explicit liveness boundaries.

- Use spill costs weighted by loop frequency and expected execution count, not just interval length.

- Rematerialize cheap constants and address expressions when cheaper than keeping a live register.

- Generate stack maps for every safepoint and deoptimization edge.

## 11.4 Instruction selection

Instruction selection is target-aware and combines patterns that the architecture can execute in one instruction: x86 addressing modes, fused compare-and-branch forms where legal, immediate operations, LEA address arithmetic, conditional moves, and AArch64 addressing/conditional-select forms. It must not select an instruction merely because it is shorter; latency, throughput, dependency chains, and front-end behavior all matter.

## 11.5 Scheduling and code layout

Scheduling respects data, effect, control, and exception dependencies. Independent loads may be moved earlier only when they cannot fault or expose changed behavior. Trace layout places the common path linearly, keeps exits compact, and keeps cold stubs away from hot instruction cache lines. Side-trace link stubs and call trampolines should be deduplicated when possible.

## 11.6 Emitter design

Each backend exposes typed emission routines rather than scattering raw bytes through optimizer code. Instruction encoders are generated or tested from declarative opcode descriptions. The emitter owns labels, branch relaxation, constant pools, relocations, alignment, unwind information, source-PC maps, block-exit maps, stack maps, snapshots, and architecture-required instruction-cache synchronization. Assembler templates may be used for complex prologues and stubs, while Tier 1 block bodies and Tier 2 trace bodies use the same validated backend interface.

## 11.7 x86-64 backend

- Baseline target: x86-64 with SSE2; feature-specialized variants are selected only after CPUID and OS-state validation.

- Support System V AMD64 and Windows x64 ABIs, including shadow space on Windows, stack alignment, variadic calls, and aggregate returns.

- Use XMM scalar operations for Lua numbers; use AVX/AVX2 only where vector work or bulk data makes it profitable.

- Respect CET/IBT requirements when enabled; generated indirect-call targets must satisfy platform policy.

- Use RIP-relative constants and bounded code-cache ranges where possible to reduce relocations and instruction size.

## 11.8 AArch64 backend

- Baseline target: AArch64 with scalar FP/NEON as guaranteed by the selected platform ABI.

- Support platform AAPCS64 calling conventions, callee-saved GPR/FP registers, stack alignment, and aggregate return rules.

- Implement correct instruction-cache maintenance and barriers before publishing generated code.

- Honor BTI and pointer-authentication policies when enabled by the platform.

- Use register-offset loads/stores, conditional select, compare branches, and address-generation patterns based on measured code quality.

## 11.9 Portable backend

The portable C interpreter is mandatory. A portable machine-code backend is not required for the first release. Where executable memory or JIT policy is unavailable, LJX remains functional through the C interpreter and may use a future portable baseline compiler only after its value is demonstrated.

## 11.10 Backend verification

Every emitter instruction has unit tests for encoding, operand constraints, relocation, and disassembly. Generated snippets are executed against reference semantics in isolated tests. Backend test suites include ABI conformance, stack unwinding, stack maps, branch-range overflow, code-cache boundary, and instruction-cache publication tests.

# 12. Tables, Strings, and Built-in Operations

## 12.1 Table representation

A Lua table is a hybrid structure: a dense array part for positive integer keys and a hash part for all other keys. Resizing and array/hash repartitioning follow Lua 5.1 semantics. The implementation may use a more cache-friendly internal hash representation, but it must preserve nil deletion, key equality, NaN-key rejection, iteration validity rules, weak-table behavior, and metamethod fallback.

## 12.2 Array part

- Use a contiguous TValue array with a power-of-two capacity selected from observed integer-key density.

- For a proven positive integer key within the array bound, compute index = key - 1 and perform a bounds-checked load/store.

- JIT bounds checks may be hoisted or eliminated only when the table storage generation and key range are guarded.

- The empty/nil representation remains the language-level absence marker; do not add an untracked “hole” sentinel to public semantics.

## 12.3 Hash part

The hash part uses open addressing with compact control metadata and separated key/value arrays. Control bytes contain empty/deleted state and a short hash fingerprint. Probing is group-oriented (initially 16 control bytes) with scalar fallback and optional SIMD fingerprint comparison. A bounded probe sequence guarantees termination. Resizing builds new storage, rehashes live entries, updates the storage generation, and publishes the new arrays atomically with respect to the owning VM thread.

A Robin Hood or SwissTable-derived probe policy may be selected only after benchmark and semantic validation. The initial implementation should prefer a simple, well-tested group-probing design over a highly clever deletion algorithm. Table iteration order is not promised, but the next-iteration behavior must remain valid according to Lua rules.

## 12.4 Inline caches

GETTABLE and SETTABLE sites use sidecar inline caches. A monomorphic cache records expected table identity, key identity or key class, storage generation, and slot. A small polymorphic cache handles a few stable table/key combinations. If mutations change the storage generation or relevant metatable epoch, the guard fails and the generic helper runs. Caches never keep unrooted GC pointers.

## 12.5 Table shapes

LJX does not require a global JavaScript-style hidden-class system. It may attach compact structural descriptors to tables that exhibit stable string-key layouts, but this is an optimization layer, not a semantic object model. Shape changes are versioned; hash-table relocation and key-set changes update the structural generation. Per-table direct-slot caches remain the baseline because they have lower conceptual and invalidation overhead.

## 12.6 Strings

Strings are immutable, length-tracked byte sequences. Short strings are interned in a per-state or shared read-mostly intern table; long strings are not required to be interned. Hashes are cached and use a per-state randomized seed. Equality first checks pointer identity, then length and hash, then bytes. The hash implementation must resist adversarial collision floods without adding avoidable cost to ordinary strings.

## 12.7 Concatenation

The CONCAT implementation computes the total result length with overflow checks, allocates one destination buffer, and copies operands once. It must preserve left-to-right evaluation and metamethod behavior. Temporary string builders are scoped to one operation and are not exposed as Lua strings until finalized. Repeated concatenation in loops may be optimized only when the optimizer proves that the observable result and allocation semantics are unchanged.

## 12.8 Builtins and library intrinsics

Hot builtins have explicit IR intrinsics with well-defined effects. Candidates include type tests, raw table access, selected math functions, string length/byte operations, numeric conversion, and common iterator operations. Each intrinsic declares whether it allocates, throws, calls metamethods, reads mutable library tables, or touches foreign state. Replacing a builtin is valid only when the relevant global/library binding is guarded or the semantics specify an immutable intrinsic.

# 13. Allocation and Garbage Collection

## 13.1 Collector choice

The initial collector is non-moving, incremental, generational mark-and-sweep. Non-moving objects simplify stable C pointers, userdata, FFI, weak references, JIT constants, and snapshots. Generational collection reduces repeated scanning of long-lived objects. Incremental slices bound routine work but do not promise a hard real-time pause bound.

## 13.2 Allocation fast paths

Small objects use per-state size-class pages and thread-local bump pointers. The fast path checks a local allocation limit, advances a pointer, writes the type header, and returns. Large objects use page-aligned dedicated or multi-page allocations. Allocation failure and GC triggers enter a slow path that can collect, grow arenas, or raise a Lua memory error.

p = alloc_ptr\[class\];  
if (LIKELY(p + size \<= alloc_limit\[class\])) {  
alloc_ptr\[class\] = p + size;  
initialize_minimal_header(p, type, size_class);  
return p;  
}  
return allocate_slow(state, type, size);

## 13.3 Generations and promotion

New objects enter the nursery/young generation. Survivors are promoted after a configurable number of young collections or when size/age policy indicates long lifetime. The initial policy uses two survival opportunities as a starting point, but the threshold is a tunable implementation parameter driven by allocation profiles. Large objects may be allocated directly into the old generation.

## 13.4 Write barriers

Every reference store that can create an old-to-young edge executes a barrier. The common path checks generation/card state and performs a compact card mark only when needed. The collector maintains remembered sets at card or object granularity. JIT-generated stores emit the correct barrier unless static type and generation facts prove it unnecessary. Barrier omission requires a verifier-visible proof.

## 13.5 Incremental marking

The collector has explicit phases: pause/setup, root scan, incremental mark, weak processing, finalizer discovery, sweep, and promote/cleanup. Work is budgeted in bytes/objects and can be scheduled at allocation slow paths, loop backedges, and API boundaries. A mutator write barrier preserves tri-color invariants. Weak tables and finalizers are processed in Lua-compatible order and are never optimized away by escape analysis.

## 13.6 Native-code safepoints and stack maps

Every native block and trace declares safepoints at calls, allocation points, explicit GC polls, loop backedges when GC work may be scheduled, and any helper that can reach the collector. A stack map identifies live object references in registers, spill slots, and shadow-root locations. At a safepoint, native code spills or exposes roots according to the relevant stack map before the collector runs. The collector never guesses which machine words are pointers.

Tier 1 block code uses compact stack maps and source-PC maps. Tier 2 traces use precise stack maps associated with snapshots and deoptimization metadata. Both are verified before code publication.

## 13.7 Root strategy

- Interpreter stacks and open upvalues are scanned using frame/prototype metadata.
- C API temporary values are protected through explicit stack roots and handle scopes.
- Native Tier 1 blocks and Tier 2 traces use precise stack maps and register-save areas.
- Foreign callbacks must enter through a registered handle scope before interacting with Lua objects.
- Constants embedded in code are either non-GC immediates or rooted through code-cache metadata.

## 13.8 Finalizers and weak references

Finalizers are never run in an arbitrary JIT instruction sequence. The collector queues finalizable objects and invokes finalizers at safe interpreter/runtime boundaries with the specified protected behavior. Resurrection is tracked. Weak tables are processed in a dedicated phase and impose conservative restrictions on virtual object elimination and object-liveness assumptions.

## 13.9 Emergency collection and memory pressure

When the allocator cannot satisfy a request, it triggers an emergency collection with finalizer behavior constrained to the documented Lua semantics. If allocation still fails, the VM raises a deterministic memory error. The allocator exposes counters for bytes allocated, bytes live, nursery survival, promotion, fragmentation, and collection time.

# 14. Calls, Closures, Coroutines, Errors, and Debugging

## 14.1 Lua-to-Lua calls

Lua-to-Lua calls use a direct interpreter frame push/pop path. Fixed-argument calls avoid generic vararg setup. The callee frame is initialized from a compact call descriptor; return placement follows the requested result count. Tail calls reuse the current frame where Lua semantics permit and where open upvalues have been closed correctly.

## 14.2 Lua-to-C calls

C calls pass through ABI adapters that establish the documented C API stack view. The runtime records a call boundary, roots all values visible to native code, and handles errors/yields according to API rules. Fast paths may specialize known C functions, but arbitrary C extensions remain opaque and effectful.

## 14.3 Closures

Lua closures reference immutable prototypes and upvalue cells. Closure creation can use inline allocation and copy compact upvalue references. Open upvalues point into stack slots; closing a frame converts them to heap cells. JIT inlining may virtualize closures only if identity, mutation, and capture semantics remain reconstructible.

## 14.4 Coroutines

Each coroutine has its own value stack, frame array, open-upvalue list, and execution status inside a lua_State. Resume/yield transitions preserve PC, frames, error context, and pending return values. Context switching is an internal state transition, not necessarily an OS context switch. Assembly-assisted switching is optional and must be benchmarked against the C implementation.

Lua 5.1 yield restrictions across C-call boundaries must be preserved. Suspended native calls require explicit continuation metadata; unsupported cases return the same error behavior as the compatibility baseline.

## 14.5 Errors and non-local control flow

Lua errors must not leave native traces with an unmaterialized state. The runtime defines protected-call barriers and error contexts per coroutine. A helper that can raise an error either returns an explicit status to generated code or enters a bridge that first publishes the saved VM state and roots before performing the required non-local transfer. No C++ destructors or language-level unwinding assumptions are used; the implementation is C23.

The JIT must not allow an arbitrary longjmp to bypass required root publication, write barriers, or code-cache state transitions. Error injection tests cover errors from metamethods, C callbacks, allocation failure, and nested protected calls.

## 14.6 Debug hooks

Line/count/call/return hooks are observable. When hooks are enabled, the VM either executes a hook-aware trace with explicit hook safepoints or deoptimizes to the interpreter at a defined boundary. The default optimized path may omit hook checks only when the runtime state proves hooks are disabled and a versioned hook epoch is guarded.

## 14.7 Debug information

Prototype metadata maps bytecode PCs to source lines and local names. JIT traces retain source-PC mappings through inlining and instruction scheduling. Tracebacks reconstruct logical Lua frames, not raw generated-code frames. The debugger may request a deoptimization barrier before inspecting locals that are virtualized or unboxed.

# 15. C API and Optional FFI

## 15.1 Public C API

The public headers expose Lua 5.1 API functions and macros with the configured ABI. Internal values are converted at API boundaries. Stack operations should use inline header helpers only where ABI safety is preserved; any macro that depends on private stack layout is not exposed. The API implementation owns stack growth, argument validation, root handling, and error semantics.

## 15.2 C API performance

- Provide direct fast paths for common stack index and type operations.

- Keep public lua_State opaque and use handles/indices rather than exposing TValue pointers.

- Avoid repeated allocation when pushing/popping batches of values by supporting reserve/check-stack operations.

- Ensure C API temporary strings and userdata are GC-rooted until ownership transfers to the Lua stack.

- Benchmark extension-heavy workloads separately from pure Lua workloads.

## 15.3 FFI scope

FFI is an optional extension module, not required for Lua 5.1 compatibility. It supports declared scalar types, pointers, arrays, structures, field access, and native calls for the target ABIs. The first release should avoid a general-purpose C compiler frontend; declarations use a constrained parser or generated binding descriptions. Unsupported ABI constructs fall back to a C bridge or produce a clear error.

## 15.4 Direct FFI calls

A trace may lower a known FFI call directly to the target ABI only when its signature, calling convention, argument representation, return convention, and memory effects are known. Unknown pointers are treated as foreign-memory effects. A native call is a safepoint unless explicitly marked leaf, non-allocating, non-throwing, and non-callback by a trusted declaration.

## 15.5 FFI safety and invalidation

FFI pointers may outlive the current trace and can expose object addresses. The runtime must define ownership, pinning, and finalizer rules. Since the initial GC is non-moving, stable addresses are simpler, but lifetime is still a correctness issue. Native callbacks re-enter through a runtime bridge that establishes a VM frame, stack roots, and error boundary.

# 16. Code Cache, Linking, and Executable Memory

## 16.1 Code-cache regions

The native code cache owns Tier 1 baseline blocks and Tier 2 traces in separate allocation classes or regions so their size, lifetime, and eviction behavior can be measured independently. Each native fragment has code bytes, immutable metadata, relocation records, source-PC/block-exit maps, stack maps, dependency references, entry points, link cells, profiling data, and an execution/lifetime state. Tier 2 traces additionally carry snapshots and virtual-object recipes. Constants that contain GC references are held in rooted metadata, not embedded as untracked raw pointers.

## 16.2 W^X policy

Generated pages must never be simultaneously writable and executable in the normal mode. Preferred implementations use separate writable and executable aliases of the same backing memory where supported; otherwise they transition page permissions during publication. Code is fully emitted and verified before executable permission is granted.

## 16.3 Publication sequence

> **1.** Reserve writable code space and emit a native block or trace, constants, relocations, source/block maps, stack maps, and (for traces) snapshots.
>
> **2.** Resolve labels and relocations; verify branch targets, entry alignment, block/trace exit metadata, and all metadata references.
>
> **3.** Perform architecture-specific instruction-cache synchronization where required.
>
> **4.** Change or publish the executable mapping with W^X intact.
>
> **5.** Publish the block or trace entry through an aligned entry/link cell using release semantics.
>
> **6.** Readers load the entry/link cell with acquire semantics and enter only fully published code.

## 16.4 Linking

Tier 1 block-to-block and block-to-interpreter links, plus Tier 2 trace-to-trace and block-to-trace links, use aligned link cells or short stubs. Link cells can be updated atomically without rewriting the native body. A code entry is immutable after publication. Invalidation redirects all relevant incoming/outgoing link cells to a valid lower-tier or deoptimization stub, then retires the code after no thread can still execute it.

## 16.5 Invalidation dependencies

Compiled blocks and traces register dependencies on prototypes, closures, table storage generations, metatables, global environment versions, library binding epochs, and extension declarations. Mutation increments the relevant version or invalidates dependent code. The dependency manager must avoid scanning every compiled fragment on every mutation; use reverse dependency lists or versioned guards depending on observed mutation cost. A block with no speculative dependency may still require invalidation when its prototype or executable mapping is retired.

## 16.6 Eviction and reclamation

The code cache evicts invalid, cold, superseded, and high-cost native blocks or traces. Eviction first unlinks entry cells, marks code retired, and waits for quiescence before releasing pages or metadata. The initial model uses per-state execution and safe-point quiescence. Any future shared code cache must adopt epochs or another proven reclamation protocol.

## 16.7 Fragmentation and compaction

Code-cache allocation uses slabs or arenas by size class, with separate accounting for baseline blocks and optimized traces. The initial implementation avoids moving live code because link cells, unwind records, debugger/profiler PCs, and source maps refer to code addresses. It may reclaim whole regions when all native fragments inside are retired. Compaction is deferred until the code-cache fragmentation profile demonstrates a need.

# 17. CPU-Specific Performance Engineering

## 17.1 Hardware feature detection

The runtime detects CPU and OS support before enabling specialized machine code. On x86-64 this includes CPUID feature bits and, for AVX families, OSXSAVE and XCR0 state. On AArch64 it uses the supported platform feature discovery mechanism. Unsupported instructions must never be emitted on a path that can execute.

## 17.2 Dispatch profiles

| **Profile**   | **Minimum target**                                        | **Policy**                                                                  |
|---------------|-----------------------------------------------------------|-----------------------------------------------------------------------------|
| x64-baseline  | x86-64 + SSE2                                             | Portable x64 code; no assumption of AVX state                               |
| x64-optimized | Detected SSE4/BMI/AVX2 features as individually available | Enable only operations with benchmarked wins                                |
| x64-advanced  | AVX-512 subsets where OS/CPU support is complete          | Optional; disabled by default for scalar VM traces unless proven beneficial |
| a64-baseline  | AArch64 platform baseline                                 | Scalar FP/NEON and ABI-correct code                                         |
| portable      | C23 and platform-supported runtime primitives             | No executable-code requirement                                              |

## 17.3 SIMD use cases

SIMD is most promising for bulk operations: string comparison, byte scanning, hashing, memory copy, control-byte group comparison, and numeric-array extensions. Ordinary Lua scalar arithmetic usually does not provide enough independent lanes to justify vectorizing one value at a time. SIMD paths require alignment-safe fallbacks and benchmark coverage for small inputs where setup cost dominates.

## 17.4 Cache hierarchy

- L1 instruction cache: compact handlers, bounded traces, cold stubs out of line, avoid excessive superinstructions.

- L1 data cache: dense TValue stack, compact frame metadata, fewer pointer indirections, small-table fast storage.

- L2: keep trace metadata and table storage locality predictable; avoid runaway specialization.

- LLC and TLB: reduce object churn, arena fragmentation, and working-set amplification.

- Code TLB: avoid scattering tiny traces across too many executable pages; region-based allocation improves locality.

## 17.5 Branches and dependency chains

Use profiling to identify high-frequency unpredictable branches. Specialization and inlining should remove repeated dynamic dispatch but not replace it with a large forest of rare guards. Independent loads can be scheduled to overlap, but memory-level parallelism is balanced against register pressure. A shorter dependency chain is often more valuable than a lower static instruction count.

## 17.6 PGO and build variants

The project ships a baseline build and may ship a PGO build produced from a documented representative workload suite. -march=native is for local benchmarks only and must not be used for portable release artifacts. Profile data is versioned and invalidated when the bytecode, interpreter layout, or runtime architecture changes materially.

## 17.7 Security and hardening

No security hardening is removed merely for an unmeasured speed claim. W^X, bytecode validation, bounds checks, pointer-cage validation, stack limits, CET/IBT or BTI policy, and FFI trust boundaries are architectural requirements. Any mitigation that materially affects performance is measured and reported as a separate configuration.

## 17.8 No-goto interpreter dispatch policy

The portable C interpreter uses standard C23 `switch` dispatch. The native x86-64 and AArch64 interpreters use generated opcode-indexed handler tables in assembly. No interpreter source uses `goto`, computed-goto extensions, label-as-value constructs, or function-pointer handler dispatch.

The default native candidate is compact token bytecode plus one opcode-table lookup and an indirect branch. Replicated dispatch tails, predecoded operation records, opcode-transition-informed handler layout, and fused execution plans are measured alternatives. Full direct-threaded streams containing raw handler addresses are research-only because pointer width, address-space randomization, relocation, cache footprint, and instruction-TLB costs may outweigh reduced decode work.

The benchmark harness records cycles per semantic bytecode, instructions per semantic bytecode, branch misses, indirect-branch behavior where hardware counters expose it, L1 instruction-cache misses, code size, and end-to-end wall time. The selected dispatch policy is per ISA/build profile and is never selected from a single microbenchmark.

# 18. Concurrency and State Isolation

## 18.1 State threading model

A lua_State is single-thread-owned during execution. Multiple independent states may run concurrently on different OS threads. A state may be transferred between threads only when stopped at a safe boundary with no active JIT frame, no active C callback, and no concurrent API access. This model avoids locks in ordinary table access, allocation, GC, and bytecode dispatch.

## 18.2 Shared resources

Immutable opcode metadata, canonical built-in descriptors, and read-only source metadata may be shared. Heap objects, tables, intern tables, allocation arenas, GC state, trace counters, and writable code caches are per state by default. Cross-state object sharing is unsupported unless a future explicit immutable-object protocol is introduced.

## 18.3 Parallel compilation

Compilation may run on a worker thread only after the recorder has frozen an immutable trace IR snapshot and rooted every referenced object. A worker may produce code and metadata but cannot mutate the live VM. Publication occurs at a safe point after validating dependencies. Parallel compilation is deferred until single-thread compilation overhead is measured as a meaningful bottleneck.

## 18.4 Shared code cache future

A process-wide immutable code cache is a future optimization. It requires code keys based on prototype identity/content, ABI, CPU feature set, runtime semantic version, and all baked-in assumptions. Mutable constants and GC references must remain in per-state cells. Reclamation requires epoch-based or hazard-pointer-like safety. It is not part of the first implementation.

# 19. Build, Tooling, and Repository Architecture

## 19.1 Languages and tools

| **Area**               | **Choice**                                                         |
|------------------------|--------------------------------------------------------------------|
| Core implementation    | C23                                                                |
| Architecture code      | GNU/LLVM assembler or generated architecture templates             |
| Build-time generators  | Python or another build-only tool; no runtime dependency           |
| Build system           | CMake or Meson with reproducible presets                           |
| Assembler/disassembler | Platform assembler and disassembler in CI                          |
| Testing                | Native unit tests, differential harness, fuzzers, sanitizer builds |
| Benchmarking           | Dedicated harness plus perf / platform PMU tooling                 |

## 19.2 Build profiles

| **Profile**  | **Configuration**                                                               |
|--------------|---------------------------------------------------------------------------------|
| Debug        | Assertions, verifier, trace checker, symbols, sanitizers, no aggressive LTO     |
| Release      | Optimized C23, optimized assembly, LTO where supported, hidden internal symbols |
| Profile      | Instrumentation and counters with minimal perturbation                          |
| PGO          | Release build using documented representative profile data                      |
| Native-local | CPU-specific flags for local experiments only                                   |
| Portable     | Baseline ISA, C interpreter, no JIT requirement                                 |
| Fuzz         | ASan/UBSan, deterministic seeds, reduced execution limits, GC stress            |

## 19.3 Compiler flags

The release baseline may use -O3, LTO, strict aliasing, hidden visibility, and platform-appropriate no-PLT options where supported. Do not apply -ffast-math globally. Use explicit per-file/per-function attributes for target-specific code. The build system must verify compiler support instead of assuming a flag exists. Security flags remain enabled unless the platform or measured configuration explicitly documents otherwise.

## 19.4 Repository layout

```text
ljx/
  include/       public Lua 5.1-compatible headers
  src/
    frontend/    lexer, parser, semantic compiler, verifier
    bytecode/    opcode definitions, decoder, serializer
    vm/          state, stack, frames, calls, coroutines
    interpreter/ portable C23 switch VM, x64 and AArch64 assembly VMs
    execution/   decoded blocks, quickening cells, superinstruction plans, block maps
    baseline/    block IR, low-latency native block compiler, block-link management
    runtime/     TValue, objects, strings, tables, API
    memory/      allocator, GC, barriers, roots
    jit/         hotness, Tier 2 recorder, trace graph, snapshots
    ir/          node storage, types, effects, verifier
    opt/         folding, GVN, loops, inline, escape analysis
    backend/     lowering, allocation, scheduling, emission
    x64/         x86-64 encoder and stubs
    aarch64/     AArch64 encoder and stubs
    codecache/   W^X, links, dependencies, eviction
    ffi/         optional declaration/call machinery
    platform/    VM memory, clocks, CPU features, ABI
  tests/         unit, differential, ABI, stress tests
  fuzz/          source, bytecode, IR, emitter fuzz targets
  benchmarks/    micro and application workloads
  tools/         disassembly, perf, trace and heap inspection
  docs/          architecture decisions and user docs
  build/         generated artifacts only
```

## 19.5 Generated files

Generated opcode headers, portable switch case metadata, native dispatch tables, fused-operation handlers, instruction encoders, block decoders, ABI descriptors, and feature tables must be reproducible from declarative source. Generated outputs are checked in only if the project’s build policy requires bootstrap simplicity; the generator and input specification remain authoritative. CI regenerates and verifies a clean diff. The generator MUST NOT emit C computed-goto constructs or handler function-pointer dispatch.

## 19.6 Diagnostics and observability

The runtime exposes opt-in counters for bytecode frequency, trace compilation, side exits, guard failures, code-cache use, allocator behavior, GC work, inline-cache states, and deoptimization reasons. A trace dump includes source PCs, IR, guards, snapshot IDs, emitted disassembly, and optimization remarks. Diagnostic features must be disabled or sampled in normal release execution.

# 20. Correctness, Security, and Verification

## 20.1 Reference execution

The portable C23 switch interpreter is the primary semantic oracle for the native assembly interpreter, quickened plans, Tier 1 baseline blocks, and Tier 2 traces. A differential test harness executes the same generated program in all modes. It compares return values, errors, observable table/IO effects, coroutine state, exact source-PC behavior, and selected debug behavior. CI also scans interpreter source for forbidden `goto`, label-as-value, computed-goto, and per-op function-pointer dispatch patterns.

## 20.2 Differential test matrix

| **Domain**   | **Required edge cases**                                                                   |
|--------------|-------------------------------------------------------------------------------------------|
| Numbers      | NaN, infinities, signed zero, subnormals, conversion boundaries, division/modulo behavior |
| Tables       | Array/hash boundary, resize, deletion, NaN keys, identity, iteration, weak keys/values    |
| Metatables   | Every relevant metamethod, mutation during execution, recursive metamethods               |
| Closures     | Open/closed upvalues, mutation, nested closure creation, tail calls                       |
| Control flow | Nested loops, break/jump behavior, varargs, multret, recursive calls                      |
| Coroutines   | Yield/resume, nested resume, errors during resume, C-boundary restrictions                |
| GC           | Allocation during JIT, minor/full collection, finalizers, resurrection, weak tables       |
| JIT          | Type instability, side exits, OSR, inlining, invalidation, code eviction, forced deopt    |
| API / FFI    | Independent C modules, callbacks, ABI edge cases, error propagation, memory lifetime      |

## 20.3 Fuzzing

- Source parser and compiler fuzzing with bounded nesting, constants, and code length.

- Bytecode verifier fuzzing with malformed opcodes, jump targets, EXTRAARG words, and indices.

- IR builder and optimizer fuzzing with randomized valid graphs and effect chains.

- Machine-code emitter fuzzing for operand combinations, branch ranges, relocation, and disassembly consistency.

- Differential execution fuzzing with randomized GC thresholds and forced trace exits.

## 20.4 Sanitizers and stress modes

CI includes AddressSanitizer and UndefinedBehaviorSanitizer. MemorySanitizer is used where supported. ThreadSanitizer covers host-side worker and publication code if asynchronous compilation is added. Stress modes force GC at every allocation boundary, force stack relocation, invalidate traces aggressively, shrink code-cache capacity, fail allocations deterministically, and force deoptimization at every guard.

## 20.5 Security boundaries

- Untrusted bytecode is fully validated before execution and bounded by resource quotas.

- JIT code generation checks every buffer size, branch displacement, relocation, and executable-memory transition.

- FFI is an explicit unsafe capability and is not implicitly enabled by loading arbitrary Lua source.

- Native pointers are never accepted as ordinary GC references without a registered representation and lifetime rule.

- All array/hash accesses generated from dynamic values are guarded before memory access.

- Code-cache reclamation cannot free code that a thread may still be executing.

## 20.6 Formal invariants and assertions

The invariants in Section 1 are implemented as executable assertions in debug builds and as verifier checks in CI. Assertions should identify the violated contract and relevant prototype/trace/PC. Release builds may remove expensive diagnostic checks only after the verifier has guaranteed the invariant.

# 21. Benchmarking and Performance Acceptance

## 21.1 Benchmark philosophy

Performance is workload-relative. LJX maintains both diagnostic microbenchmarks and application-level suites. Microbenchmarks explain a result; they do not decide a release by themselves. The project measures cold start, steady-state throughput, tail latency, memory footprint, compilation cost, and GC behavior.

## 21.2 Benchmark categories

| Category | Representative operations | Primary signals |
|---|---|---|
| Interpreter | Switch, assembly table dispatch, replicated tails, predecode | Cycles/semantic opcode, branch misses, L1I misses, code size |
| Fusion / quickening | Fused groups, cache hits/misses, generic fallback | Dispatches removed, cycles/op, cache hit rate |
| Baseline JIT | Tier 1 block compilation and block chaining | Compile cost, block hit rate, dispatches removed |
| Arithmetic | Numeric loops, mixed arithmetic, comparison | Cycles/op, branch misses, trace quality |
| Calls | Lua-to-Lua, recursion, tail calls, C API calls | Call cost, frame setup, spills |
| Tables | Integer/string lookup, insert, delete, iteration | Lookup latency, cache misses, IC hit rate |
| Strings | Hash, compare, concat, buffer growth | Bytes/s, allocations, cache bandwidth |
| Closures | Capture, upvalue read/write, closure calls | Allocation rate, indirection count |
| Objects / GC | Allocate short/long-lived objects, weak tables, finalizers | Allocation throughput, GC share, pause distribution |
| Coroutines | Resume/yield, switching, nested coroutine calls | Transition latency, frame reconstruction |
| FFI | Scalar calls, struct access, callbacks | Boundary overhead, ABI path length |
| Mixed applications | Representative scripts and libraries | Wall time, memory, startup, tail latency |
| JIT costs | Tier 2 recording/compilation, deopt, eviction | Compile ms, bytes generated, payback ratio |

## 21.3 Measurement protocol

- Pin benchmark processes to a known CPU where the OS permits; record CPU model, microcode, kernel, compiler, flags, and power policy.

- Separate cold-start, warmup, and steady-state measurements. Report compilation time rather than hiding it in warmup.

- Run repeated independent samples and report median plus dispersion or confidence intervals.

- Use PMU counters where available: cycles, instructions, IPC, branch misses, L1/L2/LLC misses, frontend/backend stalls.

- Avoid noisy shared-machine comparisons; rerun results that fall within the noise band.

- Track memory footprint, code-cache size, allocation rate, and GC time alongside wall-clock time.

## 21.4 Acceptance gates

An optimization is accepted only when it passes correctness and safety tests and demonstrates a repeatable benefit in its intended domain. The default regression gate is: no unexplained regression greater than 2% in the geometric mean of the representative suite, and no material regression in a critical workload. A proposed change must exceed measured noise; a 0.5% result on a 1.5% noisy benchmark is not evidence.

Critical path changes require before/after disassembly and counters. A microbenchmark win with an application-level regression is rejected unless the regression is an explicit, approved trade-off. The benchmark suite is versioned with its workload definitions and input seeds.

## 21.5 Optimization report template

| **Field**        | **Required content**                                           |
|------------------|----------------------------------------------------------------|
| Hypothesis       | Which machine work is expected to disappear or become cheaper? |
| Workload         | Which benchmark and application behaviors should benefit?      |
| Correctness      | Differential, edge-case, stress, and sanitizer results         |
| Codegen evidence | IR change, assembly diff, spills, branches, code size          |
| Measurements     | Median, dispersion, counters, memory, compilation/GC costs     |
| Regressions      | Which workloads got slower and why?                            |
| Decision         | Keep, reject, gate behind profile, or revisit                  |

## 21.6 Golden traces

Maintain a curated set of representative source snippets and expected IR/disassembly characteristics for arithmetic loops, table access, calls, string operations, and FFI. These are not byte-for-byte golden outputs because register allocation can evolve; they are structural checks for redundant boxing, needless calls, repeated type checks, avoidable spills, unguarded memory access, and unexpectedly large code.

# 22. Implementation Roadmap and Dependency Graph

Implementation proceeds in dependency order. The verifier, portable switch interpreter, runtime invariants, and dispatch measurement harness come before aggressive native execution. Each phase ends with a shippable, testable artifact; later phases do not silently redefine earlier semantics.

| Phase | Deliverables | Exit criteria |
|---|---|---|
| 0. Architecture freeze | Compatibility contract, ABI tuple, opcode spec, TValue profile, no-goto rule, error/GC contracts | ADRs reviewed; no unresolved representation or lifetime ambiguity |
| 1. Front end | Lexer, parser, semantic compiler, prototype format, verifier, basic-block map | Lua 5.1 conformance subset; malformed bytecode rejected |
| 2. Portable VM | C23 switch interpreter, stack/frame model, calls, closures, coroutines | Differential tests against trusted Lua 5.1 reference; no forbidden dispatch constructs |
| 3. Core runtime | Tables, strings, allocator, non-moving GC, barriers | GC stress, weak tables/finalizers, memory-safety suite |
| 4. Native interpreters | x86-64 and AArch64 opcode-table dispatch, common handlers, ABI stubs | ABI/unwind tests; measured win over portable C interpreter |
| 5. Adaptive execution | Predecode, quickening, inline caches, generated superinstructions, source-PC maps | Fewer dispatches on target workloads without semantic or code-size regressions |
| 6. Tier 1 baseline compiler | Block IR, native block compiler, link cells, block maps, OSR-ready state maps | Hot blocks execute without per-bytecode interpreter dispatch; safe fallback on every unsupported path |
| 7. Trace foundation | Hotness controller, Tier 2 recorder, trace representation, snapshots, deopt | Forced exit reconstructs exact interpreter state |
| 8. Tier 2 trace JIT | Trace SSA, x64 emitter, register allocator, code-cache publication | Useful native loop traces; differential correctness |
| 9. Trace graph and optimizer | Side traces, OSR, inlining, GVN, loop passes, escape analysis, scalar replacement | Bounded side traces and hot-workload improvements that amortize compile cost |
| 10. Native interface | C API hardening and optional FFI scalar path | Independent module and ABI tests |
| 11. AArch64 backend completion | AArch64 block/trace emitters and code-cache publication | Same semantic suite and target benchmarks |
| 12. Hardening and tuning | Fuzzing, sanitizers, PGO, table/string/GC tuning, dispatch/fusion tuning | All release gates pass; stable improvements across representative suite |

## 22.1 Dependency order

```text
Prototype + verifier + block map
              |
              v
Portable C23 switch interpreter <----> runtime objects / API
              |
              v
Native assembly table-dispatch interpreters
              |
              v
Predecode + quickening + superinstruction generator
              |
              v
Tier 1 block IR + baseline native block compiler
              |
              v
Hotness / Tier 2 recorder / snapshots
              |
              v
Typed trace SSA + verifier
              |
              v
Tier 2 trace backend + code cache
              |
              v
Side traces / OSR / invalidation / advanced optimization
              |
              v
FFI / PGO / cross-ISA hardening and tuning
```

## 22.2 Parallelizable work

Once the prototype format, TValue contract, runtime helper ABI, GC root contract, and block-boundary format are frozen, the frontend, table implementation, portable interpreter, x64 interpreter, and backend instruction encoders can be developed in parallel. The Tier 1 block compiler depends on stable frame and block-exit contracts. The Tier 2 recorder cannot be considered stable until interpreter and baseline-block frame maps, snapshots, and effect contracts are fixed. AArch64 can begin after backend abstractions and code-cache publication contracts stabilize.

# 23. Risks and Mitigations

| Risk | Impact | Mitigation / design response |
|---|---|---|
| NaN-box pointer-range assumption fails | Runtime cannot represent heap references in fast TValue form | Reserve/validate supported address range at startup; portable split-tag profile fallback |
| Trace explosion | Compile time, code-cache pressure, instruction-cache misses | Bound trace size, side exits, polymorphic cases, and Tier 2 recompilation |
| Incorrect deoptimization | Silent language corruption | Snapshot verifier, forced-exit testing, immutable snapshot metadata |
| GC misses native roots | Use-after-free / memory corruption | Precise safepoints, stack maps, root handles, stress collection at every safe point |
| Table cache becomes stale | Incorrect lookup or memory access | Storage/metatable epochs, dependency invalidation, guard before raw slot access |
| C ABI mismatch | Extensions fail or corrupt state | Published ABI tuple, independent module tests, platform ABI adapters |
| Assembly maintenance cost | Platform regressions and correctness bugs | C reference implementation, per-handler tests, disassembly and unwind CI |
| Superinstruction explosion | Instruction-cache pressure and oversized handlers | Bounded generated catalog; per-target enablement; code-size and L1I gates |
| Quickening invalidation bug | Stale raw table/global access or wrong call target | Versioned dependencies, guard-before-access rule, state-local sidecars, forced-miss tests |
| Baseline block code-cache growth | Memory pressure and instruction-TLB overhead | Compile-payback model, block eviction, bounded code size, immutable link-cell protocol |
| Poor switch lowering | Portable interpreter dispatch becomes unexpectedly expensive | Inspect compiler output; keep native assembly path; compiler/version-specific benchmarks |
| Replicated dispatch overfitting | Branch gains are offset by code footprint | Experimental profile only; require end-to-end win and L1I evidence |
| Over-optimization hurts cold start | Short scripts become slower | Tiered compilation, adaptive thresholds, compile-payback model |
| Overfitting to one CPU | Poor cross-platform results | Baseline profiles, runtime dispatch, target-specific benchmark suites |
| FFI pointer lifetime errors | Memory safety and GC corruption | Explicit pin/ownership rules, roots, callback bridges, opt-in FFI |
| Error/longjmp skips VM publication | Broken GC or stale interpreter state | Protected error bridge, published shadow roots and snapshots before transfer |
| Unmeasured “clever” optimization | Complexity without real speedup | Required hypothesis, counters, representative suite, regression gates |

## 23.1 Highest-risk subsystems

The highest-risk correctness systems are deoptimization, GC visibility from native code, C API error/callback boundaries, and quickening invalidation. The highest-risk performance systems are Tier 2 trace quality, table access specialization, baseline block-code growth, superinstruction code footprint, and interpreter dispatch/call overhead. Each requires dedicated ownership, tests, metrics, and architecture documentation.

# 24. Frozen Decisions and Deferred Extensions

## 24.1 Frozen baseline decisions

| ID | Decision | Status / consequence |
|---|---|---|
| ADR-001 | Implementation language is ISO C23; architecture code is assembly | FROZEN; C23 reference semantics, generated/native assembly for target-specific paths |
| ADR-002 | Lua 5.1.5 semantics and public C API are the compatibility baseline | FROZEN; private bytecode and object layouts are not compatible |
| ADR-003 | Register-based VM with fixed 32-bit primary instruction words | FROZEN; EXTRAARG handles extended operands |
| ADR-004 | x86-64 primary, AArch64 secondary, portable C23 semantic fallback | FROZEN |
| ADR-005 | No source-level `goto`, computed-goto extension, label-as-value dispatch, or per-op function-pointer dispatch in interpreter code | FROZEN; portable VM uses `switch`, native VM uses generated opcode-indexed assembly dispatch |
| ADR-006 | Adaptive interpreter uses immutable bytecode plus per-state predecode, quickening, inline caches, and generated superinstruction plans | FROZEN; no raw handler pointers in canonical bytecode |
| ADR-007 | Tier 1 is a low-latency native basic-block compiler; Tier 2 is the optimizing tracing JIT | FROZEN; block compilation removes per-bytecode dispatch, trace compilation optimizes sustained hot paths |
| ADR-008 | Typed trace SSA with partitioned effect/memory dependencies | FROZEN |
| ADR-009 | Snapshots, side traces, OSR, and region-local deoptimization are mandatory | FROZEN |
| ADR-010 | 64-bit NaN-boxed fast profile plus 16-byte portable compatibility profile | FROZEN with startup validation/fallback |
| ADR-011 | Non-moving incremental generational mark-and-sweep GC | FROZEN for v1 |
| ADR-012 | Per-state allocation, GC, and writable code cache; one OS thread owns a state | FROZEN for v1 |
| ADR-013 | W^X code publication and immutable native code bodies with controlled link cells | FROZEN |
| ADR-014 | LLVM is not a runtime dependency | FROZEN; offline comparison remains allowed |
| ADR-015 | FFI is optional and isolated from baseline Lua compatibility | FROZEN |

## 24.2 Deferred extensions

| Extension | Reason deferred | Prerequisite to reconsider |
|---|---|---|
| Shared cross-state code cache | Complex identity, invalidation, GC constants, and reclamation | Stable per-state cache; evidence that duplicate compile cost matters |
| Concurrent GC | Adds barriers and synchronization to every relevant path | Measured pause pressure and rigorous memory model |
| Moving/compacting GC | Complicates FFI pointers, userdata, code constants, and snapshots | Demonstrated fragmentation/heap-locality limitation |
| Portable native JIT backend | Increases architecture and W^X surface | Demand for supported platform and stable backend abstraction |
| Graph-coloring allocator | Compile-time cost may exceed runtime benefit | Tier 2 profiles showing register pressure dominates |
| Advanced table shapes | Could add version/invalidation overhead | Measured object-style access workload where shape cache wins |
| Parallel trace compilation | Snapshot immutability and publish synchronization needed | Single-thread compile overhead shown to be material |
| Fast-math profile | Changes floating-point behavior | Explicit user opt-in and separate semantic test contract |
| Full direct-threaded bytecode | Pointer-sized streams and relocation/cache costs may outweigh saved decode work | Target-specific evidence from an isolated build, with no change to canonical bytecode |
| Dynamic superinstruction code generation | Adds code-cache, security, invalidation, and compile-cost complexity | Static generated catalog shown insufficient by representative profiles |

## 24.3 Required architecture decision records

Any future change to TValue representation, prototype format, calling convention, GC model, IR effect partitions, deoptimization state, code publication, public ABI, no-goto interpreter contract, superinstruction catalog, or tier transition policy requires a numbered ADR. An ADR records context, alternatives, chosen decision, semantic implications, performance hypothesis, compatibility consequences, and rollback plan.

# Appendix A. Core Data Structures

## A.1 Runtime state

lua_State (conceptual, private)  
GlobalState \*global;  
CoroutineState main_thread;  
AllocatorState alloc;  
GCState gc;  
JitState jit;  
Table \*registry;  
Table \*environment;  
uint64_t mutation_epoch;  
uint32_t hook_epoch;  
uint32_t flags;  
  
GlobalState (per state-group in v1)  
StringInternTable \*strings;  
ObjectPageMap \*pages;  
BuiltinDescriptor \*builtins;  
RuntimeLimits limits;

## A.2 Adaptive execution plan

```c
typedef struct DecodedOp {
    uint16_t op_id;             // canonical or generated fused operation id
    uint16_t flags;
    uint32_t source_pc;         // first canonical bytecode PC
    uint32_t source_span;       // bytecode words covered by this operation
    uint32_t operand_a;
    uint32_t operand_b;
    uint32_t operand_c;
} DecodedOp;

typedef struct BasicBlockDesc {
    uint32_t start_pc;
    uint32_t end_pc;
    uint32_t first_decoded_op;
    uint16_t decoded_op_count;
    uint16_t flags;
    uint32_t successor_first;
    uint16_t successor_count;
    uint16_t predecessor_count;
} BasicBlockDesc;

typedef struct QuickeningCell {
    uint32_t state;
    uint32_t key_kind;
    uint64_t expected_identity_or_epoch;
    uint32_t storage_generation;
    uint16_t case_count;
    uint16_t miss_count;
    uint32_t dependency_id;
} QuickeningCell;

typedef struct BlockEntryCell {
    _Atomic(uintptr_t) executable_target;
    uint32_t generation;
    uint32_t flags;
} BlockEntryCell;

typedef struct ExecutionPlan {
    DecodedOp *ops;
    BasicBlockDesc *blocks;
    QuickeningCell *quickening;
    BlockEntryCell *block_entries;
    uint32_t generation;
    uint32_t flags;
} ExecutionPlan;
```

The plan is per runtime/state and is never serialized as canonical bytecode. It contains no raw handler addresses. Entry cells may refer to published native block/trace entries or to interpreter stubs; their publication and reclamation follow the code-cache link-cell protocol. The exact production layout is selected by profiling and must preserve source-PC recovery.

## A.3 Table

Table (conceptual)  
GCHeader header;  
TValue \*array;  
uint32_t array_size;  
uint32_t array_used_hint;  
ControlByte \*ctrl;  
HashEntry \*entries;  
uint32_t hash_capacity;  
uint32_t hash_used;  
uint32_t hash_deleted;  
Table \*metatable;  
uint32_t storage_generation;  
uint32_t metatable_epoch;  
uint8_t flags; // weak keys/values, frozen/internal states  
  
HashEntry (conceptual, key/value separated in production layout)  
TValue key;  
TValue value;

## A.4 Native block metadata

```c
typedef struct NativeBlockDescriptor {
    BlockId id;
    BlockState state;
    CodeRange code;
    EntryPoint entry;
    BlockExitMap *exits;
    StackMapTable *stack_maps;
    DependencyList *dependencies;
    LinkCell *successor_links;
    SourceMap *source_map;
    uint64_t compile_cost;
    uint32_t code_size;
    uint32_t guard_count;
} NativeBlockDescriptor;
```

A native block descriptor records the exact bytecode range and all state needed to enter, link, exit, invalidate, and reclaim the block. A block exit is either a known successor link, a semantic helper transition, or a fully described interpreter fallback.

## A.5 Trace metadata

```c
typedef struct TraceDescriptor {
    TraceId id;
    TraceTier tier;
    TraceState state;
    CodeRange code;
    EntryPoint entry;
    SnapshotTable *snapshots;
    StackMapTable *stack_maps;
    DependencyList *dependencies;
    LinkCell *exit_links;
    SourceMap *source_map;
    uint64_t compile_cost;
    uint64_t estimated_hotness;
    uint32_t code_size;
    uint32_t guard_count;
    uint32_t side_trace_count;
} TraceDescriptor;
```

## A.6 Snapshot

Snapshot  
SnapshotId id;  
BytecodePC resume_pc;  
FrameRecipe\[\] frames;  
SlotRecipe\[\] slots;  
VirtualObjectRecipe\[\] virtual_objects;  
UpvalueRecipe\[\] upvalues;  
ReturnContinuation continuation;  
uint32_t root_frame_index;  
  
SlotRecipe = { source_kind, value_id_or_constant, target_slot, flags }  
SourceKind = SSA_VALUE \| CONSTANT \| VIRTUAL_FIELD \| EXISTING_SLOT

## A.7 Runtime helper ABI

All helpers called from interpreter assembly or generated code use a small documented internal ABI. The descriptor specifies argument registers, clobbers, preserved VM state, return status, whether the helper may allocate, whether it may raise, whether it may yield, and whether it is a safepoint. No helper is callable from JIT code until its metadata is declared.

| **Helper class** | **Allocates** | **May raise/yield**                   | **Safepoint**  | **Caller obligation**                      |
|------------------|---------------|---------------------------------------|----------------|--------------------------------------------|
| Leaf numeric     | No            | No                                    | No             | Pass valid unboxed operands                |
| Read-only lookup | No by default | May raise via metamethod fallback     | Potentially    | Guarded cache or interpreter-visible frame |
| Mutating table   | Maybe resize  | May raise                             | Yes            | Publish roots and effects                  |
| Allocator / GC   | Yes           | May raise memory error                | Yes            | Stack map or explicit handle roots         |
| C API / FFI      | Unknown       | May raise/callback/yield per contract | Yes by default | ABI bridge and root frame                  |

# Appendix B. Bytecode and IR Opcode Families

## B.1 Core bytecode semantic groups

| **Opcode group**  | **Required behavior**                                                            |
|-------------------|----------------------------------------------------------------------------------|
| MOVE / LOAD       | Copy TValue, load constants, set nil/boolean, preserve register bounds           |
| Arithmetic        | Lua 5.1 numeric semantics and errors; no accidental integer subtype              |
| Comparison        | Exact Lua truth and comparison behavior; metamethod-aware where required         |
| Branch            | Validated targets and correct source-PC accounting                               |
| Table             | Array/hash, key semantics, metatable fallback, write barrier on reference stores |
| Global / upvalue  | Environment and closure cell semantics with mutation visibility                  |
| Call / return     | Fixed/multiple results, varargs, tail-call frame reuse, error boundaries         |
| Closure / close   | Capture descriptors, open upvalue ordering, close at scope/return                |
| Concat / length   | String and metamethod semantics                                                  |
| Generic iteration | Iterator call, state/control values, result movement                             |
| Fused execution plan | Internal generated operation that combines multiple canonical bytecodes | Exact source-PC span, component semantics, hook/debug checkpoints, effect summary |

## B.2 IR operation families

| **Family**    | **Representative nodes**                           | **Required metadata**                                       |
|---------------|----------------------------------------------------|-------------------------------------------------------------|
| Constants     | K_NIL, K_BOOL, K_NUM, K_STR                        | Exact value and representation                              |
| Boxing        | BOX, UNBOX, TAG_TEST                               | Source/target type and guard dependency                     |
| Arithmetic    | ADD_F64, SUB_F64, MUL_F64, DIV_F64, MOD_LUA        | Strict FP semantics and exception behavior                  |
| Exact integer | ADD_I53, SUB_I53, MUL_I53, RANGE_GUARD             | Range proof and deopt snapshot                              |
| Table         | TGET_ARRAY, TGET_HASH, TSET, TNEW                  | Table identity/storage generation/effect tokens             |
| Object        | FLOAD, FSTORE, UPVALUE_LOAD, UPVALUE_STORE         | Alias/effect partition                                      |
| Call          | CALL_LUA, CALL_BUILTIN, CALL_C, FFI_CALL           | ABI, side effects, safepoint, error/yield properties        |
| Guard         | GUARD_TYPE, GUARD_VALUE, GUARD_EPOCH, GUARD_BOUNDS | Snapshot ID and assumption dependency                       |
| Memory        | LOAD, STORE, MEMCPY, BOUNDS_CHECK                  | Address space, alignment, alias class, barrier requirements |
| Allocation    | ALLOC, VIRTUAL_ALLOC, MATERIALIZE                  | Object descriptor, size, GC/safepoint metadata              |
| Control       | TRACE_EXIT, LOOP_BACKEDGE, SIDE_LINK               | Target snapshot, trace/region metadata                      |

## B.3 Effect declarations

Each canonical bytecode opcode, generated fused operation, and IR opcode has a machine-readable descriptor declaring input/output type rules, source-PC behavior, effect partitions read/written, possible allocation, possible error, possible yield, safepoint status, alias properties, and whether the operation is speculatable. The optimizer and execution-plan generator consume these descriptors; they do not maintain scattered ad hoc assumptions about individual operations.

# Appendix C. Trace Compilation and Exit Protocols

## C.1 Root trace compilation

function compile_root(loop_header):  
recorder = begin_recording(loop_header, interpreter_state)  
while recorder.active:  
op = execute_one_interpreter_step()  
if not recorder.can_record(op):  
abort_recording(reason(op))  
return INTERPRET  
recorder.record(op, current_vm_state)  
if recorder.closed_loop_at_header():  
ir = recorder.finish()  
verify_ir(ir)  
t2 = compile_tier2_trace(ir)  
verify_code_and_metadata(t2)  
publish_wx(t2)  
return t2  
return INTERPRET

## C.2 Guard exit

```text
native_guard_failure(exit_id, machine_state):
    trace = current_trace_descriptor()
    snapshot = trace.snapshots[exit_id]
    publish_gc_roots(trace.stack_maps, machine_state)
    values = recover_ssa_values(snapshot, machine_state)
    objects = materialize_virtual_objects(snapshot, values)
    frames = rebuild_lua_frames(snapshot, values, objects)
    install_interpreter_state(frames)
    resume_interpreter(snapshot.resume_pc)
```

A trace guard exit reconstructs the exact logical frame region represented by the snapshot. It may return to the interpreter first; the runtime can select a valid baseline block at a later safe transition.

### C.2.1 Tier 1 block side exit

```text
baseline_block_exit(exit_id, machine_state):
    block = current_block_descriptor()
    recipe = block.exits[exit_id]
    publish_gc_roots(block.stack_maps, machine_state)
    values = recover_block_values(recipe, machine_state)
    frames = rebuild_lua_frames(recipe, values)
    install_interpreter_state(frames)
    resume_interpreter(recipe.resume_pc)
```

Tier 1 side exits do not require virtual-object materialization unless the block compiler has introduced a representation that needs it. Their exit recipes still have to reconstruct every live TValue slot and exact bytecode PC.

## C.3 Trace invalidation

invalidate(dependency):  
for trace in dependency.reverse_users:  
mark_invalid(trace)  
redirect_entry_and_exit_link_cells(trace, DEOPT_STUB)  
enqueue_for_retirement(trace)  
  
reclaim_retired():  
for trace in retired_traces:  
if no_active_execution_epoch_can_reference(trace):  
release_code_and_metadata(trace)

## C.4 Rules for direct memory operations

A native load/store is permitted only when the compiler has a valid object or region pointer, a proven or guarded bound, an alignment contract compatible with the selected instruction, an alias/effect dependency, a live-object proof, and any required write barrier. If any property is unknown, use a runtime helper or a checked slow path.

# Appendix D. Release Gates and Definition of Done

## D.1 Per-subsystem completion

| Subsystem | Definition of done |
|---|---|
| Frontend / verifier | Lua 5.1 tests pass; malformed bytecode rejected; limits enforced |
| Portable switch interpreter | Differential suite matches; errors, coroutines, hooks, tables behave correctly; no forbidden dispatch syntax |
| Assembly interpreter | ABI/unwind/handler tests pass; statistically significant wins in intended paths |
| Quickening / fusion | Source-PC mapping, cache invalidation, forced misses, hook/debug semantics, and code-size gates pass |
| Tier 1 block compiler | Compiled blocks preserve semantics; block linking, invalidation, safepoints, and interpreter exits pass |
| Runtime / GC | Stress collection passes; all roots visible; finalizer/weak semantics correct |
| Recorder / IR | Verifier passes on every trace; abort behavior bounded; no incomplete semantics |
| Deoptimization | Forced exit at each guard reconstructs exact interpreter state |
| Backend | Emitter tests, ABI, relocation, W^X, stack maps, disassembly tests pass |
| Code cache | Invalidation, linking, eviction, and quiescent reclamation pass stress suite |
| C API / FFI | Independent modules and callback/error tests pass for each supported ABI |
| Performance | No unexplained critical regression; wins exceed noise and include end-to-end results |

## D.2 Release checklist

- All mandatory correctness, differential, sanitizer, fuzz-smoke, and ABI tests pass.

- All published backends pass architecture-specific emitter and execution suites.

- GC stress during native blocks, native traces, and forced deoptimization produces no invalid roots or stale references.

- Code-cache W^X, block/trace linking, and reclamation tests pass with invalidation during active execution.

- The benchmark report includes cold start, steady state, JIT compilation, memory use, and GC cost.

- Compatibility claims are limited to tested Lua 5.1.5 semantics and the published ABI tuple.

- Known limitations and unsupported platform/FFI cases are documented in the release notes.

## D.3 Definition of architecture complete

The architecture is ready for implementation when the frozen decisions are accepted, all data-layout contracts and helper ABIs are versioned, the bytecode and IR verifiers are specified, the GC/deoptimization/error protocols are testable, and the roadmap dependencies have named owners. The architecture is not “complete” merely because every subsystem has a name; each must have an explicit contract and failure behavior.

# Appendix E. Reference Material and Terminology

## E.1 Reference material

The source proposal cited the following LuaJIT materials as architectural background. They are useful implementation references, not normative specifications for LJX:

- LuaJIT overview: https://luajit.org/luajit.html

- LuaJIT source repository: https://github.com/LuaJIT/LuaJIT

- DynASM: https://luajit.org/dynasm.html

- LuaJIT assembler implementation: https://github.com/LuaJIT/LuaJIT/blob/v2.1/src/lj_asm.c

- LuaJIT runtime and tuning documentation: https://luajit.org/running.html

- LuaJIT FFI documentation: https://luajit.org/ext_ffi.html

- LuaJIT garbage collector implementation: https://github.com/LuaJIT/LuaJIT/blob/v2.1/src/lj_gc.c

## E.2 Terminology

| Term | Meaning |
|---|---|
| Bytecode prototype | Immutable compiled Lua function representation plus constants and child prototypes |
| Sidecar | Mutable runtime metadata stored separately from immutable bytecode |
| Quickening | Guarded specialization of an interpreter operation based on runtime observations |
| Superinstruction | Generated internal operation that executes a safe sequence of canonical bytecodes with fewer dispatches |
| Execution plan | Per-runtime decoded blocks, quickening cells, and fused-operation metadata |
| Baseline block | Verified basic block compiled to native code by Tier 1 |
| Trace | Specialized native path recorded from actual execution by Tier 2 |
| Root trace | Trace associated with a hot loop header |
| Side trace | Trace compiled from a guard exit path |
| OSR | On-stack replacement from interpreter or baseline block state into native code |
| Snapshot | Recipe to reconstruct interpreter-visible state at a native guard/trace exit |
| Deoptimization | Materializing a snapshot and resuming interpreter semantics |
| Effect SSA | Versioned dependencies representing observable memory/runtime effects |
| Safepoint | Native execution point where GC/runtime state is made precisely visible |
| Link cell | Indirection cell used to connect or redirect native block/trace entries and exits safely |
| W^X | Memory policy preventing simultaneous write and execute permission |
| Tier 0 / Tier 1 / Tier 2 | Interpreter, baseline native basic-block compiler, optimizing tracing JIT |

# 25. Runtime Profiling and Feedback-Directed Optimization

## 25.1 Purpose and Design Goals

LJX introduces a unified runtime profiling and feedback-directed optimization subsystem.

Its purpose is to collect information about actual program execution and use that information to guide optimization decisions throughout the existing execution architecture.

The system extends the existing hotness counters, quickening cells, inline caches, trace recorder, optimization pipeline, and PGO infrastructure. It does not replace any of them.

The central objective is to ensure that LJX spends optimization effort on the operations, functions, branches, and execution paths that provide the greatest expected performance improvement.

### Primary goals

- Collect accurate information about frequently executed code.
- Identify stable runtime types and value distributions.
- Identify frequently executed branches and their probabilities.
- Identify profitable function-call and inlining opportunities.
- Identify repeated table access patterns.
- Measure allocation behavior and object lifetime characteristics.
- Measure trace quality, guard failures, side exits, and deoptimization frequency.
- Predict whether additional optimization is likely to repay its compilation cost.
- Adapt compilation thresholds and specialization decisions to observed workloads.
- Keep profiling overhead sufficiently low that profiling does not materially damage execution performance.
- Preserve exact Lua 5.1.5 semantics regardless of profile accuracy or availability.

### Design invariants

1. Runtime profiling is advisory and MUST NOT determine program semantics.
2. Incorrect, incomplete, stale, or unavailable profile information MUST NOT cause incorrect execution.
3. Every optimization based on speculative runtime information MUST retain the necessary guards, dependencies, and fallback behavior.
4. Profile collection MUST NOT retain otherwise unreachable Lua objects.
5. Profiling data MUST have bounded memory consumption.
6. Profile updates MUST respect the single-thread ownership model of each `lua_State`.
7. Profiling overhead MUST be independently measurable.
8. Every feedback-directed optimization MUST remain compatible with snapshots, OSR, deoptimization, and code-cache invalidation.

## 25.2 Profiling Architecture

Runtime profiling is implemented as a subsystem attached to the existing per-runtime prototype sidecars and JIT state.

The profiling system consists of five logical components:

| Component | Responsibility |
|---|---|
| Profile Collector | Collect runtime observations and execution counters |
| Profile Store | Maintain bounded profile data associated with prototypes and execution sites |
| Profile Analyzer | Derive stable characteristics, probabilities, and confidence estimates |
| Optimization Feedback Interface | Deliver profile information to existing compiler and optimizer components |
| Optimization Evaluator | Measure the effectiveness and profitability of previous optimization decisions |

### 25.2.1 Data flow

```text
Interpreter / Tier 1 / Tier 2
             |
             v
       Profile Collector
             |
             v
         Profile Store
             |
             v
       Profile Analyzer
             |
             v
   Optimization Feedback Interface
             |
       +-----+------+
       |            |
       v            v
  Tier 1 Compiler  Tier 2 Optimizer
       |            |
       +-----+------+
             |
             v
     Native Code Generation
             |
             v
    Optimization Evaluator
             |
             v
       Profile Collector
```

The feedback loop is continuous but bounded.

The collector does not require expensive global analysis after every observation. Updates occur locally, while aggregation and analysis occur at defined execution boundaries, compilation requests, or profiling intervals.

### 25.2.2 Ownership

- Prototype-specific profile data belongs to the corresponding per-runtime sidecar.
- Coroutine-specific measurements belong to the owning runtime state.
- JIT optimization results belong to the corresponding native block or trace descriptors.
- Process-wide immutable profiling metadata may be shared.
- Mutable profile state is not shared between independently executing `lua_State` instances by default.

The implementation MUST NOT introduce locks into ordinary VM operations merely to update profiling information.

## 25.3 Runtime Instrumentation

Profiling instrumentation is placed at selected execution points.

The implementation supports three instrumentation levels.

| Level | Description | Intended use |
|---|---|---|
| Level 0 | Minimal hotness and execution counters | Normal execution |
| Level 1 | Selected type, branch, call, table, and allocation observations | Adaptive optimization |
| Level 2 | Detailed diagnostic profiling and optimization telemetry | Development, tuning, and benchmarking |

Level 0 is always available.

Level 1 is enabled selectively for sites where additional information can materially improve optimization decisions.

Level 2 is explicitly opt-in and MUST NOT impose its full overhead on ordinary release execution.

### 25.3.1 Instrumentation locations

The collector MAY instrument:

- Function entries.
- Basic-block entries.
- Loop backedges.
- Conditional branch outcomes.
- Arithmetic operations selected for specialization.
- Table and global accesses.
- Function call sites.
- Allocation paths.
- Inline-cache hits and misses.
- Trace guard failures.
- Side-trace exits.
- Native block and trace entries.
- Deoptimization events.

Profiling MUST NOT require instrumentation of every bytecode instruction during ordinary execution.

### 25.3.2 Counter representation

Counters use compact, bounded representations.

The default implementation uses saturating integer counters. Frequently updated counters may use sampling or batched updates where this reduces overhead.

A counter MUST NOT wrap around and accidentally classify cold code as extremely hot.

Counters may be reset, decayed, or replaced when the profiling epoch changes.

## 25.4 Runtime Type Profiling

Type profiling tracks the actual types observed at selected bytecode and IR execution sites.

This information is especially useful for adaptive specialization and trace compilation.

### 25.4.1 Observed categories

The profiler distinguishes:

- Nil.
- Boolean.
- Number.
- String.
- Table.
- Lua closure.
- C function.
- Userdata.
- Thread.
- CData, when enabled.
- Unknown or mixed values.

Numeric observations MAY additionally track:

- Integral versus non-integral values.
- Exactly representable integer ranges.
- Positive and negative values.
- Whether observed values are frequently within specific ranges.
- NaN and infinity observations where relevant.

Numeric subcategories are optimization information only. They MUST NOT change Lua's default floating-point number semantics.

### 25.4.2 Type profile states

A profiling site can transition through:

```text
EMPTY
  |
  v
MONOMORPHIC
  |
  v
POLYMORPHIC
  |
  v
MEGAMORPHIC
```

Definitions:

- EMPTY: No meaningful observations have been collected.
- MONOMORPHIC: One observed type or specialization dominates.
- POLYMORPHIC: A small number of recurring types or specializations are observed.
- MEGAMORPHIC: A large or unstable collection of types is observed.

The exact polymorphic capacity is an implementation parameter.

Megamorphic sites MUST stop accumulating unbounded specialization entries.

### 25.4.3 Optimization integration

Type profiles inform:

- Numeric specialization.
- Guard placement.
- Unboxing decisions.
- Inline-cache configuration.
- Call-target specialization.
- Trace recording priorities.
- Selective devirtualization.
- Register representation selection.

Profiles do not replace runtime guards.

A previously stable type distribution can change at any time.

## 25.5 Branch Profiling

The profiler records conditional branch behavior.

For selected branches, it tracks:

- Taken count.
- Not-taken count.
- Total executions.
- Recent branch distribution.
- Profile confidence.
- Whether branch behavior has changed significantly.

The analyzer derives an estimated branch probability:

\[
P(\text{taken}) =
\frac{N_{\text{taken}}}
{N_{\text{taken}}+N_{\text{not-taken}}}
\]

When insufficient observations exist, the analyzer marks the estimate as low confidence rather than treating it as reliable.

### 25.5.1 Optimization applications

Branch profiles inform:

- Native block layout.
- Trace selection.
- Likely-path placement.
- Unlikely-path separation.
- Conditional instruction selection.
- Guard ordering.
- Side-trace compilation priorities.

The compiler SHOULD place frequently executed paths along efficient control-flow routes while keeping uncommon exits compact.

Branch probability information MUST NOT be used to eliminate a branch unless an independent semantic proof or valid runtime guard establishes that elimination is safe.

## 25.6 Call-Site Profiling

Call-site profiling identifies frequently executed functions and their observed targets.

Each selected call site may track:

- Invocation count.
- Observed Lua closure targets.
- Observed C function targets.
- Target frequency distribution.
- Call-target stability.
- Recursive call behavior.
- Calls that frequently cross the Lua/C boundary.
- Calls that repeatedly fail speculative specialization.

### 25.6.1 Call-site classifications

| Classification | Meaning |
|---|---|
| Monomorphic | One dominant target |
| Polymorphic | A small number of recurring targets |
| Megamorphic | Many targets or unstable target distribution |
| Recursive | Calls repeatedly enter the same recursive function family |
| Unknown | Target characteristics are unavailable or unreliable |

Object identity information MUST use lifetime-safe identifiers, handles, or properly invalidated references. A profile MUST NOT keep a function alive solely because it was previously observed at a call site.

### 25.6.2 Optimization applications

Call-site profiles inform:

- Direct-call specialization.
- Selective Lua-function inlining.
- Builtin expansion.
- Call-target guard placement.
- Devirtualization.
- Tail-call optimization opportunities.
- Frame setup specialization.
- Tier 2 recording decisions.

Inlining decisions MUST consider more than call frequency.

The optimizer also accounts for function size, expected code growth, recursion, guard requirements, trace length, deoptimization cost, and expected remaining execution.

A frequently called function is not automatically profitable to inline.

## 25.7 Table-Access Profiling

Table profiling tracks repeated access patterns and structural stability.

The profiler MAY record:

- Integer-key versus non-integer-key access.
- String-key access.
- Frequently recurring key identities.
- Array-part versus hash-part access.
- Read/write ratios.
- Storage-generation changes.
- Metatable changes.
- Cache hit/miss frequency.
- Repeated accesses to the same table identity.
- Structural stability of commonly accessed tables.

### 25.7.1 Structural profiling

LJX may identify tables that exhibit stable structural layouts.

This information can help decide when to use:

- Direct-slot lookup.
- Existing inline caches.
- Small polymorphic access caches.
- Optional structural descriptors.
- Generic hash-table lookup.

This subsystem does not require a global hidden-class object model.

Structural profiling extends the existing per-table generation and inline-cache architecture.

### 25.7.2 Invalidation

Any cached table-access assumption MUST remain protected by the appropriate table identity, storage generation, metatable epoch, and other required dependencies.

Profile information alone never grants permission for unchecked table access.

When a table becomes structurally unstable, the profiler records that change and the optimizer may reduce specialization.

## 25.8 Allocation Profiling

Allocation profiling identifies the memory behavior of running programs.

The profiler tracks:

- Allocation count.
- Allocated bytes.
- Allocation size distribution.
- Object-type distribution.
- Nursery allocation frequency.
- Promotion frequency.
- Approximate object survival rates.
- Large-object allocation frequency.
- Allocation-triggered collection frequency.
- GC time attributable to relevant allocation workloads.

### 25.8.1 Object-lifetime analysis

The collector's existing generational information is used to estimate lifetime distributions.

For example:

- Objects that usually die during their first young collection are short-lived.
- Objects that survive several young collections are longer-lived.
- Objects frequently promoted into the old generation are candidates for long-lived classification.

The system MUST avoid maintaining an expensive per-object profiling record for every allocation.

Sampling, generation statistics, and aggregated object-type counters are preferred.

### 25.8.2 Optimization applications

Allocation profiles inform:

- Inline allocation decisions.
- Escape-analysis priorities.
- Virtual-object optimization priorities.
- Allocation sinking opportunities.
- Allocation fast-path tuning.
- Nursery sizing experiments.
- GC scheduling and collection policy tuning.

Allocation profiles may influence collector policy parameters, but they MUST NOT weaken write barriers, root visibility, finalizer semantics, or weak-reference correctness.

## 25.9 JIT and Optimization-Quality Profiling

LJX must measure the quality of its own optimizations.

A compiled trace is not necessarily profitable merely because it executes natively.

The profiler records information about native execution and optimization effectiveness.

### 25.9.1 Required measurements

For each relevant native block or trace:

- Compilation time.
- Generated code size.
- Execution count.
- Estimated execution frequency.
- Guard count.
- Guard failure frequency.
- Side-exit frequency.
- Side-trace attachment count.
- Deoptimization count.
- Time or sampled cost spent in native execution.
- Time spent in compilation and recording.
- Code-cache pressure attributable to the fragment.

### 25.9.2 Trace effectiveness

The analyzer estimates how effectively a trace remains on its intended execution path.

For example:

A trace with a high execution count and very few guard failures is potentially a good candidate for further optimization.

A trace that repeatedly exits because its assumptions do not hold may need:

- Broader specialization.
- A different trace shape.
- A side trace.
- Reduced specialization.
- Generic fallback execution.

Repeated guard failures MUST NOT cause unlimited recompilation.

### 25.9.3 Optimization effectiveness records

Every major optimization MAY produce an effectiveness record containing:

| Field | Description |
|---|---|
| Optimization ID | Identifies the applied transformation |
| Target | Block, trace, function, or site |
| Compilation cost | Time or estimated cycles spent compiling |
| Code growth | Additional generated native code |
| Expected benefit | Estimated execution savings |
| Observed benefit | Measured or sampled execution improvement |
| Invalidations | Number of relevant dependency invalidations |
| Exit behavior | Guard failures and deoptimizations |
| Decision | Retain, refine, reduce, or abandon specialization |

These records allow later optimization decisions to account for the actual behavior of previous decisions.

## 25.10 Profile Analysis and Confidence

Raw counters are not sufficient for reliable decisions.

The Profile Analyzer derives higher-level information from collected observations.

Each analyzed profile MAY include:

- Total observation count.
- Recent observation count.
- Long-term observation count.
- Distribution estimates.
- Confidence classification.
- Stability classification.
- Last-update epoch.
- Observation decay information.
- Known invalidation state.

### 25.10.1 Profile stability

A profile is considered stable when its observed characteristics remain sufficiently consistent across multiple observation intervals.

Stability is evaluated independently for each profiling category.

A stable type profile does not imply a stable branch profile or stable call-target profile.

The analyzer MUST distinguish:

- Consistently stable behavior.
- Recently changed behavior.
- Highly variable behavior.
- Insufficiently observed behavior.

### 25.10.2 Confidence

The profiler MUST NOT treat a small number of observations as definitive.

Confidence depends on observation volume, distribution concentration, recent changes, and the particular profiling category.

A high-confidence profile can justify stronger optimization prioritization.

It cannot eliminate the requirement for guards when an optimization remains speculative.

## 25.11 Profile-Guided Optimization Integration

The Optimization Feedback Interface exposes analyzed profile information to the existing Tier 1 and Tier 2 compilation pipelines.

It does not introduce an independent compiler or replace the existing optimization pipeline.

### 25.11.1 Tier 1 integration

Tier 1 may use profile information for:

- Block compilation prioritization.
- Simple type-specialized lowering.
- Frequently used call-site selection.
- Inline-cache configuration.
- Branch layout.
- Local optimization selection.

Tier 1 MUST preserve its low compilation-latency objective.

Expensive profile analysis MUST NOT become a mandatory part of every Tier 1 compilation.

### 25.11.2 Tier 2 integration

Tier 2 may use profile information for:

- Root trace recording priorities.
- Side-trace selection.
- Selective inlining.
- Guard placement and ordering.
- Loop optimization priorities.
- Type specialization.
- Range-analysis priorities.
- Escape-analysis priorities.
- Scalar replacement opportunities.
- Code layout.
- Recompilation decisions.

The recorder's actual execution observations remain authoritative for the path being recorded.

External profile data is supporting evidence, not a substitute for recording and validating the current execution path.

### 25.11.3 Optimization selection

The optimizer uses profile information to prioritize passes and compilation work.

An expensive optimization is considered when:

1. The target is sufficiently hot.
2. The profile indicates a relevant opportunity.
3. The expected runtime savings justify compilation cost.
4. Code growth remains within the applicable budget.
5. The transformation can preserve the existing semantic and deoptimization contracts.

An optimization that cannot demonstrate a plausible benefit SHOULD be skipped.

## 25.12 Adaptive Optimization Policies

LJX uses adaptive policies to adjust optimization decisions according to observed execution behavior.

The policies operate above the existing compilation mechanisms. They do not change the established execution tiers.

### 25.12.1 Compilation thresholds

Compilation thresholds may adapt to:

- Observed execution frequency.
- Recent hotness growth.
- Profile stability.
- Expected remaining execution.
- Compilation latency.
- Previous recording aborts.
- Previous trace effectiveness.
- Code-cache pressure.
- Memory pressure.

The existing hotness controller remains responsible for execution-tier transitions.

The profiling subsystem supplies better information to that controller.

### 25.12.2 Specialization thresholds

Specialization thresholds may adapt to:

- Type concentration.
- Call-target stability.
- Cache hit rates.
- Guard failure rates.
- Megamorphic behavior.
- Repeated invalidations.

The system SHOULD avoid creating specialized code for behavior that is too unstable to repay its additional guards and code size.

### 25.12.3 Hysteresis

Adaptive decisions MUST use hysteresis.

A profile should not repeatedly alternate between specialization and generic execution because of small short-term changes.

The controller uses:

- Separate activation and deactivation criteria.
- Minimum observation intervals.
- Cooldown periods after failed compilation.
- Bounded specialization counts.
- Profile confidence thresholds.

This reduces optimization oscillation and repeated compilation waste.

## 25.13 Optimization Profitability Model

The profiler provides data to a profitability estimator.

A conceptual profitability model is:

\[
S_{\text{expected}} =
N_{\text{remaining}}
\cdot
(C_{\text{old}}-C_{\text{new}})
-
C_{\text{compile}}
-
C_{\text{record}}
-
C_{\text{maintenance}}
\]

Where:

- \(N_{\text{remaining}}\) is the estimated remaining execution count.
- \(C_{\text{old}}\) is the estimated execution cost before optimization.
- \(C_{\text{new}}\) is the estimated execution cost after optimization.
- \(C_{\text{compile}}\) is compilation cost.
- \(C_{\text{record}}\) is recording and analysis cost.
- \(C_{\text{maintenance}}\) estimates additional guard, invalidation, and code-cache costs.

The model is an estimate, not a proof of performance.

The implementation MUST account for uncertainty in its estimates.

A compilation request SHOULD be rejected or deferred when its expected benefit is insufficient to justify its total cost.

### 25.13.1 Reoptimization

Already-compiled code may be reconsidered when:

- Its profile changes significantly.
- It repeatedly exits through the same guard.
- Its assumptions become unstable.
- A new optimization opportunity is identified.
- Its previous optimization is no longer profitable.

Reoptimization MUST remain bounded.

The existing valid native fragment or a valid lower execution tier remains available until replacement code is fully verified and published.

## 25.14 Profile Persistence and Reuse

LJX MAY support exporting and importing runtime profiles.

Persistent profiles allow repeated executions of the same program to benefit from previously observed workload characteristics.

This feature is optional and must not become a requirement for normal VM execution.

### 25.14.1 Profile identity

A persistent profile must identify the program information to which it belongs.

The identity MAY include:

- Prototype format version.
- Source or bytecode content fingerprint.
- Prototype structure fingerprint.
- Profiling schema version.
- Relevant runtime semantic version.
- Optional platform and target metadata.

A profile that does not match its target MUST be rejected or selectively discarded.

### 25.14.2 Profile contents

Persistent profiles may contain:

- Execution frequency estimates.
- Type distributions.
- Branch probabilities.
- Call-target classifications.
- Table-access characteristics.
- Allocation statistics.
- Optimization effectiveness history.

Profiles MUST NOT directly restore executable addresses, native code pointers, GC pointers, stale runtime object identities, or unverified optimization assumptions.

### 25.14.3 Trust and validation

Persistent profiles are optimization hints and MUST be treated as untrusted input.

The loader validates:

- Format version.
- File bounds and lengths.
- Record counts.
- Checksums.
- Prototype identity.
- Enum and state ranges.
- Numeric counter bounds.
- Resource limits.

Corrupt or incompatible profile data MUST fail safely without preventing normal program execution.

## 25.15 Profiling Overhead and Resource Control

Profiling must not become a significant execution bottleneck.

The collector therefore uses bounded instrumentation, selective observation, and adaptive sampling.

### 25.15.1 Overhead controls

The implementation supports:

- Saturating counters.
- Counter sampling.
- Batched counter updates.
- Selective instrumentation.
- Fixed-size polymorphic profile entries.
- Bounded site counts.
- Lazy profile creation.
- Profile epoch resets.
- Periodic aggregation.
- Optional diagnostic profiling.

Profile data MUST be stored separately from canonical immutable bytecode.

### 25.15.2 Memory budgets

The profiling subsystem has configurable limits for:

- Total profile memory.
- Per-prototype profile memory.
- Per-site specialization entries.
- Maximum polymorphic cases.
- Maximum stored call targets.
- Diagnostic record retention.
- Persistent profile size.

When a limit is reached, the system reduces detail, stops collecting low-value observations, or discards stale profiles.

It MUST NOT grow profiling memory without bound.

### 25.15.3 Profiling disablement

Profiling can be reduced or disabled for a running state, subject to the requirements of active compilation and execution.

Disabling optional profiling MUST NOT invalidate otherwise valid native code.

Minimal execution hotness information may remain active where necessary for the established tiering policy.

## 25.16 Concurrency and State Isolation

The profiling architecture follows Section 18.

A `lua_State` is owned by one OS thread during execution.

Mutable profile data for that state is updated by its owning thread without requiring general-purpose synchronization on normal execution paths.

Independent states maintain independent mutable profiles by default.

### 25.16.1 Compilation workers

If parallel compilation is enabled in a future implementation:

1. The profile snapshot is frozen or copied into an immutable compilation input.
2. The compilation worker reads the snapshot without mutating the live profile.
3. Generated code and metadata are verified.
4. Dependencies and target assumptions are revalidated.
5. Publication occurs through the existing safe-point and code-cache publication protocol.

A background compiler MUST NOT directly modify mutable profile state belonging to an executing VM.

## 25.17 Correctness and Safety Requirements

Profiling information is never a correctness authority.

The following requirements are mandatory:

- Type profiles cannot authorize unguarded operations on dynamic values.
- Branch profiles cannot remove semantically necessary control flow.
- Call profiles cannot bypass required call-target validation.
- Table profiles cannot bypass storage-generation or metatable checks.
- Allocation profiles cannot remove required GC barriers.
- Lifetime estimates cannot establish object liveness.
- JIT effectiveness records cannot authorize unsafe code-cache reclamation.
- Persistent profiles cannot bypass bytecode or native-code verification.
- Profile changes cannot modify canonical prototypes or alter Lua-visible behavior.

The portable C23 switch interpreter remains the semantic oracle.

All optimized execution forms must continue to produce equivalent observable Lua behavior.

## 25.18 Diagnostics and Observability

LJX provides optional profiling diagnostics.

The diagnostic interface should expose:

- Function and block execution frequencies.
- Type distribution summaries.
- Branch probability estimates.
- Call-target classifications.
- Table-cache hit/miss distributions.
- Allocation and survival statistics.
- Trace compilation and execution statistics.
- Guard failure and deoptimization summaries.
- Optimization profitability estimates.
- Profile memory consumption.

### 25.18.1 Optimization explanations

The compiler SHOULD support optimization remarks describing:

- Which profile information motivated an optimization.
- Which transformation was selected.
- Which assumptions were guarded.
- Which optimization opportunities were rejected.
- Why a trace was not compiled or recompiled.
- Why an existing specialization was reduced or abandoned.

Remarks are diagnostic data and are disabled or sampled in normal release execution.

## 25.19 Testing and Verification

The profiling subsystem requires dedicated correctness, overhead, and integration tests.

### Unit tests

- Counter saturation and reset behavior.
- Profile-site creation and destruction.
- Type-state transitions.
- Polymorphic entry limits.
- Branch probability calculation.
- Call-target classification.
- Profile confidence calculation.
- Stability and decay behavior.
- Profitability estimation.
- Profile persistence validation.

### Integration tests

- Tier 1 compilation using type and branch profiles.
- Tier 2 trace selection using profile information.
- Profile-guided inlining.
- Profile-guided side-trace selection.
- Guard failure feedback.
- Trace reoptimization.
- Megamorphic fallback.
- Table mutation and profile invalidation.
- Allocation profiling under collection pressure.
- Profile isolation across independent states.
- Profile loading with incompatible program fingerprints.

### Stress tests

- Profile memory exhaustion.
- Counter saturation.
- Rapidly changing type distributions.
- Repeated call-target changes.
- Repeated table resizing.
- Repeated trace invalidation.
- High allocation rates.
- Repeated compilation failures.
- Profile persistence corruption.
- Profiling enabled and disabled during supported execution boundaries.

### Differential correctness

The same programs must execute correctly with:

1. Profiling disabled.
2. Minimal profiling enabled.
3. Adaptive profiling enabled.
4. Detailed diagnostic profiling enabled.

All modes must preserve the same observable Lua semantics.

## 25.20 Performance Acceptance

The profiling architecture is accepted only when it demonstrates measurable improvements in the existing benchmark suite.

The evaluation must report:

- Profiling-disabled baseline performance.
- Minimal profiling overhead.
- Adaptive profiling overhead.
- Detailed profiling overhead.
- Profile memory consumption.
- Compilation latency.
- Number of additional or avoided compilations.
- Guard failure rates.
- Native code size.
- Execution-time changes.
- Cold-start and steady-state effects.

Profiling must be evaluated separately for arithmetic, table-heavy, call-heavy, allocation-heavy, coroutine-heavy, and mixed application workloads.

A profile-guided optimization is accepted only when its benefits exceed measurement noise and its total costs are justified.

An improvement to one workload must not conceal a material regression elsewhere.

The existing Section 21 performance acceptance requirements remain authoritative.

## 25.21 Implementation Priority

Implementation proceeds incrementally.

| Phase | Deliverable | Exit criteria |
|---|---|---|
| 1 | Unified profile data model | Bounded, per-state profile storage and validated site identities |
| 2 | Basic execution and branch profiling | Accurate counters with measured low overhead |
| 3 | Type and call-site profiling | Correct monomorphic, polymorphic, and megamorphic classification |
| 4 | Table and allocation profiling | Reliable integration with existing runtime metadata |
| 5 | JIT effectiveness profiling | Guard, exit, compilation, and code-size measurements |
| 6 | Optimization feedback interface | Tier 1 and Tier 2 can consume analyzed profiles |
| 7 | Adaptive optimization policies | Stable thresholds, hysteresis, and bounded recompilation |
| 8 | Profitability evaluation | Compilation decisions account for observed optimization results |
| 9 | Profile persistence | Validated, optional profile export and import |
| 10 | Full integration and tuning | Correctness, overhead, and representative performance gates pass |

## 25.22 Architecture Constraints and Non-Goals

This section does not introduce:

- A replacement interpreter.
- A replacement bytecode format.
- A replacement IR.
- A replacement JIT architecture.
- A new execution tier.
- A new garbage collector.
- A mandatory external profiling runtime.
- A mandatory machine-learning model.
- A requirement for persistent profiles.
- A requirement for concurrent execution of one `lua_State`.

The profiling system is an incremental addition to the architecture established by Sections 3, 6, 7, 8, 9, 10, 16, 18, 19, and 21.

It extends the existing system rather than creating a parallel implementation.

## 25.23 Final Design Principle

LJX should not spend equal optimization effort on every part of a program.

It should identify where execution time is actually being spent, determine which runtime characteristics are sufficiently stable to exploit, estimate whether an optimization will repay its cost, and adapt when observed behavior changes.

Runtime feedback must improve the quality of optimization decisions without becoming a source of semantic assumptions.

# Final Architecture Statement

LJX is a register-based Lua 5.1-compatible VM with an assembly-specialized interpreter, a tiered tracing JIT, typed trace SSA with partitioned effects, a direct native backend, and a non-moving incremental generational collector. Its performance strategy is to specialize only where runtime evidence justifies it, preserve exact language behavior through guards and snapshots, and spend assembly effort only on measured critical paths.

The decisive engineering rule is simple: the fastest implementation is not the one with the most complicated optimizer, the most hand-written assembly, or the largest number of CPU-specific tricks. It is the one that consistently performs the least work while remaining correct across the workloads and machines it claims to support.

---

## Version 1.1 interpreter decision summary

The production interpreter does not use source-level `goto`, computed-goto extensions, label-as-value dispatch, per-opcode function-pointer calls, or raw handler pointers in canonical bytecode. The portable implementation is a standard C23 `switch` loop. Native x86-64 and AArch64 builds use generated opcode-indexed assembly handler tables. The runtime reduces interpreted dispatch through quickening and a bounded generated superinstruction catalog. Hot basic blocks move to a Tier 1 baseline native compiler; persistently hot loops move to the Tier 2 optimizing tracing JIT.

This architecture does not claim that one dispatch sequence is universally fastest. The selected per-target configuration must be supported by disassembly, performance counters, code-size measurements, and representative end-to-end workloads. The largest intended win is dispatch elimination through native block and trace execution, not a claim that an exotic interpreter dispatch can beat every alternative.
