
**Status:**  architecture
**Implementation languages:** C23 and hand-written assembly\
**Primary objective:** Maximum execution speed\
**Compiler strategy:** Tracing JIT with an optimizing SSA compiler\
**Initial target:** x86-64\
**Secondary targets:** AArch64 and portable C\
**Optimization philosophy:** Hand-tune the critical execution path, minimize dynamic-language overhead, and specialize aggressively when runtime evidence makes specialization safe.

## **1. Executive design**

We are designing a new, extremely high-performance Lua implementation, not merely wrapping Lua in a JIT compiler.

The central principle is:

**The interpreter should be fast enough to execute immediately, and the JIT should make frequently executed code behave as close to optimized native code as possible.**

The architecture combines five major systems:

1. A register-based bytecode VM with a hand-optimized assembly interpreter.
2. A tracing JIT that records frequently executed paths.
3. An optimizing compiler built around SSA-form intermediate representation.
4. A native code generator with manually tuned x86-64 machine-code emission.
5. A compact runtime with carefully optimized object representations, tables, strings, allocation, garbage collection, and calls.

This follows a proven broad architectural direction: LuaJIT itself combines an assembly-written interpreter with an SSA-based tracing compiler and optimized native-code backends. We will take that general approach as a starting point, then give the implementation a stricter performance-engineering architecture.&#x20;

[image](https://www.google.com/s2/favicons?domain=https://luajit.org\&sz=32)

luajit.org+1



One important constraint: no design can honestly guarantee the fastest possible implementation across every CPU and workload. We will instead define measurable performance targets, architecture-specific implementations, and a process that continuously rejects slower optimizations.

## **2. Design decisions**

| Area              | Decision                                                                  |
| ----------------- | ------------------------------------------------------------------------- |
| Language          | Lua 5.1-compatible core semantics                                         |
| Runtime           | Register-based VM                                                         |
| Interpreter       | Hand-written assembly on primary targets                                  |
| JIT               | Trace-based, hot-path-driven                                              |
| IR                | Typed, SSA-based, compact                                                 |
| Optimizer         | Aggressive specialization and elimination                                 |
| Code generation   | Direct machine-code emission                                              |
| Primary ISA       | x86-64                                                                    |
| Secondary ISA     | AArch64                                                                   |
| Portable fallback | C                                                                         |
| Allocation        | Fast allocation paths with slow-path helpers                              |
| GC                | Incremental generational collector                                        |
| FFI               | Optional low-overhead native interface                                    |
| Concurrency       | Independent VM states; carefully controlled shared runtime objects        |
| Build             | C compiler, assembler, generated VM definitions                           |
| Validation        | Differential tests, stress tests, benchmarks, and machine-code inspection |

The compatibility target is deliberately scoped. Lua 5.1 is the baseline language and API target; optional extensions can provide additional functionality. A compatibility layer must not silently change the semantics of existing programs.

## **3. Performance objectives**

We optimize in this order:

1. Reduce the number of instructions executed.
2. Reduce expensive branches and unpredictable branches.
3. Reduce memory dependencies and cache misses.
4. Keep frequently accessed VM state in registers.
5. Eliminate unnecessary type checks through specialization.
6. Eliminate allocations and reference-count-like bookkeeping from hot paths wherever semantics permit.
7. Reduce dispatch, call, and return overhead.
8. Reduce generated-code size without sacrificing execution speed.
9. Improve startup and compilation costs without damaging steady-state performance.

We measure at multiple levels.

| Metric                     | Purpose                                 |
| -------------------------- | --------------------------------------- |
| Instructions per bytecode  | Interpreter efficiency                  |
| Cycles per bytecode        | Dispatch and VM overhead                |
| Instructions per operation | Native execution efficiency             |
| Cycles per operation       | Actual CPU cost                         |
| Branch misses              | Branch prediction quality               |
| L1/L2/LLC misses           | Memory behavior                         |
| Allocations per operation  | Runtime overhead                        |
| Compilation time           | JIT responsiveness                      |
| Generated code size        | Instruction-cache pressure              |
| Throughput                 | End-to-end workload performance         |
| Latency                    | Short-running and interactive workloads |

**A higher instruction count is not automatically slower, and a higher instructions-per-second number is not automatically better.** We optimize measured execution time and workload-specific throughput, not vanity metrics.

## **4. Runtime architecture**

### **4.1 Overall execution pipeline**

```

                    LUA SOURCE
                         |
                         v
                  LEXER / PARSER
                         |
                         v
                  BYTECODE GENERATOR
                         |
                         v
                   BYTECODE PROTO
                         |
              +----------+----------+
              |                     |
              v                     v
        ASM INTERPRETER        HOTNESS MONITOR
              |                     |
              |                     v
              |                 JIT RECORDER
              |                     |
              |                     v
              |                  SSA IR
              |                     |
              |                     v
              |                  OPTIMIZER
              |                     |
              |                     v
              |              REGISTER ALLOCATOR
              |                     |
              |                     v
              |                ASM BACKEND
              |                     |
              |                     v
              |               MACHINE CODE
              |                     |
              +----------+----------+
                         |
                         v
                   NATIVE EXECUTION
                         |
                         v
                  TRACE EXIT / DEOPT
                         |
                         v
                   ASM INTERPRETER

```

Every execution path must preserve identical Lua semantics.

The interpreter is not a disposable fallback. It is the execution engine for cold code, compilation fallback, unsupported operations, and recovery from failed JIT assumptions.

### **4.2 Value representation**

Use an optimized 64-bit tagged value representation.

The primary implementation uses NaN-boxing:

- IEEE-754 doubles are stored directly.
- Tagged NaN encodings represent non-number values.
- Heap references use compact pointer payloads.
- Booleans and nil have dedicated tags.
- Strings, tables, functions, threads, userdata, and CData have distinct type tags.

All numeric NaNs are canonicalized to a reserved numeric NaN representation, allowing tagged values to use otherwise available NaN encodings.

Heap objects must fit within the supported virtual-address cage. On x86-64, the runtime reserves an appropriate lower-address region. Platforms that cannot guarantee the pointer representation use a conventional tagged-union fallback.

**Critical optimization:** JIT-generated code should not repeatedly decode boxed values.

Once a type guard succeeds, values should remain unboxed in machine registers for as long as possible.

For example:

```
Boxed TValue
     |
     v
Type Guard
     |
     v
Unboxed XMM Register
     |
     v
Native Arithmetic
     |
     v
Box Only When Needed
```

This removes a considerable amount of dynamic-language overhead.

### **4.3 Object layout**

All garbage-collected objects use a common header.

Conceptually:

```
typedef struct GCHeader {
    uint32_t type;
    uint32_t flags;
} GCHeader;
```

The actual layout may include allocation-size and GC metadata in separate side structures where doing so improves alignment and cache behavior.

Object-specific layouts:

| Object       | Layout                                        |
| ------------ | --------------------------------------------- |
| String       | Header, cached hash, length, character data   |
| Table        | Header, array storage, hash storage, metadata |
| Lua function | Header, prototype, upvalue references         |
| C function   | Header, native function pointer               |
| Userdata     | Header, payload, finalizer metadata           |
| Thread       | Header, VM state, stack                       |
| CData        | Header, type descriptor, native data          |

Objects should have predictable alignment and minimal pointer indirection.

### **4.4 Strings**

Strings are immutable.

Implement:

- Hash caching.
- String interning.
- Short-string optimization.
- Allocation directly into size-class arenas.
- Fast equality using pointer equality first.
- Length and hash checks before byte comparisons.
- Specialized concatenation paths.
- Efficient string-buffer growth.
- Avoidance of unnecessary intermediate allocations.

String concatenation should use a specialized buffer strategy rather than repeatedly allocating and copying entire intermediate strings.

## **5. Bytecode architecture**

### **5.1 Register-based bytecode**

Use a fixed-width 32-bit instruction format.

Proposed encoding:

```
31        24 23        16 15         8 7          0
+-----------+------------+------------+------------+
|     B     |     C      |     A      |    OPCODE  |
+-----------+------------+------------+------------+
```

A second encoding interpretation provides a 16-bit operand where appropriate.

Instruction formats:

- ABC: Three operands.
- AD: One 8-bit operand and one 16-bit operand.
- Extended: Additional operand words for large constants or jumps.

Benefits:

- Cheap instruction decoding.
- Compact instruction streams.
- Efficient dispatch.
- Predictable alignment.
- Straightforward assembler implementation.

Set an initial maximum of 255 simultaneously addressable registers per frame, with an extended operand mechanism for operations requiring larger indices.

### **5.2 Instruction families**

The bytecode instruction set should include:

| Family      | Instructions                            |
| ----------- | --------------------------------------- |
| Movement    | MOVE, LOADNIL, LOADBOOL                 |
| Constants   | LOADK, LOADKX                           |
| Arithmetic  | ADD, SUB, MUL, DIV, MOD, POW            |
| Unary       | UNM, NOT, LEN                           |
| Comparison  | EQ, LT, LE                              |
| Control     | JMP, TEST, TESTSET                      |
| Tables      | GETTABLE, SETTABLE, NEWTABLE            |
| Globals     | GETGLOBAL, SETGLOBAL                    |
| Functions   | CLOSURE, CALL, TAILCALL, RETURN         |
| Loops       | FORPREP, FORLOOP, TFORCALL, TFORLOOP    |
| Closures    | GETUPVAL, SETUPVAL                      |
| Metamethods | Specialized metamethod-aware operations |
| Runtime     | VARARG, SELF, CONCAT                    |

The bytecode generator should perform basic optimizations:

- Constant folding.
- Dead instruction elimination.
- Register reuse.
- Jump simplification.
- Instruction fusion where semantics permit.
- Specialized common instruction sequences.

### **5.3 Bytecode quickening**

Keep bytecode immutable after validation.

Maintain a separate inline-cache structure associated with each relevant instruction.

For example:

```
GETTABLE
    |
    v
Check cached table identity
    |
    +---- Match ----> Direct slot access
    |
    +---- Miss -----> General lookup
```

Cache:

- Table identity.
- Table layout or structural version.
- Key type.
- Resolved array or hash location.
- Relevant metamethod state.

Cache invalidation must occur whenever an assumption becomes invalid.

Polymorphic sites may store a small number of specialized cases before falling back to general lookup.

## **6. Assembly interpreter**

Primary performance-critical subsystem

This is where we explicitly avoid treating the interpreter as an ordinary C switch statement.

### **6.1 Architecture**

The interpreter is implemented as hand-written assembly for each supported ISA.

Its responsibilities:

- Instruction dispatch.
- Arithmetic operations.
- Stack manipulation.
- Function calls and returns.
- Register access.
- Comparisons and branches.
- Common table operations.
- Loop execution.
- Interpreter-to-JIT transitions.
- JIT-to-interpreter transitions.

C handles complicated operations and infrequent slow paths.

### **6.2 x86-64 VM register allocation**

Reserve the following physical registers for the internal interpreter convention:

| Register | Purpose                  |
| -------- | ------------------------ |
| R15      | Current Lua state        |
| R14      | VM stack base            |
| R13      | Bytecode program counter |
| R12      | Current frame            |
| RBP      | VM stack top             |
| RBX      | Dispatch table base      |

These registers are callee-saved under both the normal System V AMD64 ABI and Windows x64 ABI.

This allows C slow-path functions to preserve the interpreter's core state.

The actual assembly entry and exit sequences must still obey each platform's stack alignment, unwind, and call requirements.

XMM registers are available for numeric operations and temporary values.

### **6.3 Dispatch**

Use an indirect jump dispatch table.

Schematic Intel-syntax example:

```
.Ldispatch:
    movzx eax, byte ptr [r13]
    add   r13, 4
    jmp   qword ptr [rbx + rax*8]
```

Each opcode handler ends in the common dispatch path unless it transfers control elsewhere.

Important optimizations:

- Keep the dispatch table in a register.
- Avoid unnecessary VM-state memory accesses.
- Keep opcode handlers compact.
- Use direct native branches for VM-level control flow.
- Use specialized handlers for frequent operations.
- Fuse common sequences where testing demonstrates a benefit.
- Avoid unnecessary flag dependencies.
- Minimize spills and reloads.

We should test multiple dispatch implementations:

1. Indirect threaded dispatch.
2. Replicated dispatch sequences.
3. Direct-threaded internal execution.
4. Computed-goto C fallback.

The winning implementation is determined separately for each target architecture.

### **6.4 Arithmetic handlers**

Basic arithmetic should have the shortest possible valid execution path.

Example:

```
; Conceptual floating-point add handler.
; Assumes operands have already been checked as numbers.

movsd xmm0, [r14 + operand_a_offset]
addsd xmm0, [r14 + operand_b_offset]
movsd [r14 + result_offset], xmm0

jmp .Ldispatch
```

Real handlers should ideally avoid reloading operands from memory by keeping useful values in registers and specializing the interpreter where the bytecode pattern permits it.

### **6.5 Call and return**

CALL and RETURN are particularly important.

Implement dedicated assembly paths for:

- Lua-to-Lua calls.
- Lua-to-C calls.
- Tail calls.
- Fixed argument counts.
- Variable argument calls.
- Return-value placement.
- Frame restoration.

Optimize the common Lua-to-Lua call path so it does not unnecessarily enter generic C dispatch machinery.

Tail calls should reuse frames where Lua semantics permit.

### **6.6 Superinstructions**

Introduce fused bytecode handlers for common patterns.

Examples:

```
GETGLOBAL + CALL
GETTABLE + CALL
MOVE + MOVE
LOADK + ADD
COMPARE + CONDITIONAL BRANCH
```

These are candidate fusions, not mandatory fusions.

Fusion should be implemented selectively because larger handlers can increase instruction-cache pressure.

Debug hooks, tracing, and instruction observability must retain their required behavior.

## **7. JIT compiler**

### **7.1 Tracing strategy**

Use a tracing JIT rather than primarily compiling entire functions independently.

The recorder observes execution and records operations along frequently executed paths.

This allows us to specialize code around observed types, objects, branches, and call targets.

Example:

```
local sum = 0

for i = 1, 100000 do
    sum = sum + i
end

return sum
```

Initially, bytecode execution uses the interpreter.

When the loop becomes hot:

1. Start trace recording.
2. Record loop initialization.
3. Record arithmetic operations.
4. Record comparisons.
5. Record loop continuation.
6. Convert recorded operations to SSA IR.
7. Optimize.
8. Generate native machine code.
9. Link the trace to the interpreter dispatch path.

The next execution can use the compiled trace.

### **7.2 Hotness tracking**

Maintain counters for:

- Loop backedges.
- Function entries.
- Frequently executed call sites.
- Frequently taken side exits.

Use saturating counters to avoid unnecessary expensive bookkeeping.

Use adaptive compilation thresholds based on:

- Recording cost.
- Observed execution frequency.
- Trace length.
- Compilation time.
- Previous compilation results.
- Available code-cache capacity.

Do not assume every hot location deserves compilation.

A short-lived function can become hot without ever executing enough times to repay compilation cost.

### **7.3 Trace recorder**

The recorder must understand:

- Arithmetic.
- Comparisons.
- Branches.
- Table access.
- Table updates.
- Globals.
- Upvalues.
- Function calls.
- Closures.
- Loops.
- Common library functions.
- FFI operations.
- Type changes.

The recorder should maintain an exact mapping between active interpreter slots and recorded SSA values.

Unsupported operations must cause a controlled recording abort or explicit fallback.

Never silently record an operation with incomplete semantics.

### **7.4 Side traces**

Side traces are essential.

A trace that specializes a variable as a number may encounter a string.

Instead of repeatedly returning to the interpreter, record a specialized secondary trace for the alternative path.

Structure:

```
              ROOT TRACE
                  |
           +------+------+
           |             |
         Guard A       Guard B
           |             |
         Exit A        Exit B
           |             |
       SIDE TRACE A  SIDE TRACE B
```

Limit side-trace proliferation.

A useful side trace must demonstrate enough repeated execution to justify its compilation and code-cache cost.

### **7.5 Snapshots and deoptimization**

Every guard that may exit must have a recovery description.

A snapshot contains:

- Bytecode PC.
- Active frame information.
- Live stack slots.
- Type information.
- References to materialized objects.
- Upvalue state where necessary.
- Required return and continuation state.

On guard failure:

1. Identify the applicable snapshot.
2. Reconstruct the interpreter state.
3. Materialize values that have been eliminated or kept only in registers.
4. Restore the correct bytecode position.
5. Resume interpretation or enter an existing side trace.

This is a correctness-critical subsystem.

Incorrect deoptimization is not an acceptable optimization trade-off.

## **8. Intermediate representation**

### **8.1 SSA IR**

Use a compact, typed, SSA-based intermediate representation.

Each value has one definition.

Operations refer to other IR values by index.

Example:

```
v1 = LOAD_SLOT 0
v2 = LOAD_SLOT 1
v3 = ADD_NUMBER v1, v2
v4 = COMPARE_LT v3, v5
GUARD_TRUE v4
```

Actual IR should also track:

- Type information.
- Constants.
- Side effects.
- Memory dependencies.
- Alias information.
- Guard conditions.
- Deoptimization requirements.
- Register-class requirements.

### **8.2 IR operation families**

| Family         | Operations                |
| -------------- | ------------------------- |
| Constants      | KNUM, KINT, KSTR, KNIL    |
| Loads          | SLOAD, FLOAD, ALOAD       |
| Stores         | SSTORE, FSTORE, ASTORE    |
| Arithmetic     | ADD, SUB, MUL, DIV, MOD   |
| Comparisons    | EQ, LT, LE, CMP           |
| Bit operations | BAND, BOR, BXOR, SHL, SHR |
| Type checks    | ISNUM, ISSTR, ISTAB       |
| Guards         | GUARD, GUARD_TYPE         |
| Tables         | TGET, TSET, TNEW          |
| Calls          | CALL, CALLN, CARG         |
| Memory         | LOAD, STORE, BOUNDS       |
| Control        | LOOP, BRANCH              |
| Runtime        | GCSTEP, FFI_CALL          |

IR operations should be small enough to optimize individually but expressive enough to represent meaningful machine instructions.

### **8.3 Type specialization**

Lua's dynamic typing creates substantial overhead.

We eliminate repeated type checks through guards.

Example:

```
LOAD slot A
GUARD A is number
UNBOX A

LOAD slot B
GUARD B is number
UNBOX B

ADD native doubles
```

After the guards, arithmetic uses unboxed native values.

Type instability should not cause incorrect execution. It should cause a controlled trace exit.

### **8.4 Optimization passes**

The optimizer should contain the following passes.

| Pass                             | Purpose                               |
| -------------------------------- | ------------------------------------- |
| Constant propagation             | Replace known values                  |
| Constant folding                 | Evaluate known expressions            |
| Dead-code elimination            | Remove unused computations            |
| Common subexpression elimination | Reuse equivalent computations         |
| Global value numbering           | Detect equivalent SSA values          |
| Loop-invariant code motion       | Move invariant operations             |
| Strength reduction               | Replace expensive operations          |
| Load forwarding                  | Reuse previously loaded values        |
| Store elimination                | Remove overwritten stores             |
| Escape analysis                  | Determine whether objects escape      |
| Allocation sinking               | Delay unnecessary allocations         |
| Bounds-check elimination         | Remove redundant checks               |
| Type narrowing                   | Use narrower representations          |
| Branch simplification            | Eliminate predictable conditions      |
| Call inlining                    | Remove avoidable call overhead        |
| Instruction fusion               | Improve machine instruction selection |

### **8.5 Strict semantic optimization**

Optimizations must preserve Lua behavior.

Important constraints:

- Preserve signed-zero behavior.
- Preserve NaN comparison semantics.
- Respect numeric conversion behavior.
- Do not reorder observable side effects.
- Do not eliminate metamethod calls unless guards prove they are unnecessary.
- Preserve table key equality and hash semantics.
- Preserve garbage-collection reachability.
- Preserve coroutine and error behavior.

FMA and reassociation must not be enabled under strict numerical semantics when they change observable floating-point results.

An optional fast-math mode can be considered separately with explicitly relaxed numerical guarantees.

## **9. Native code generator**

Second major performance-critical subsystem

The code generator is responsible for converting SSA IR into highly optimized machine code.

It should not depend on LLVM for the normal JIT execution path.

LLVM may be useful as an experimental comparison backend, but our primary backend should directly control instruction selection, register allocation, code layout, and branch placement.

### **9.1 Backend architecture**

```
          OPTIMIZED SSA IR
                  |
                  v
           MACHINE LOWERING
                  |
                  v
          INSTRUCTION SELECTOR
                  |
                  v
          REGISTER ALLOCATION
                  |
                  v
          SPILL / RELOAD PASS
                  |
                  v
            SCHEDULER
                  |
                  v
          MACHINE ASSEMBLER
                  |
                  v
          RELOCATION / PATCHING
                  |
                  v
            CODE CACHE
```

### **9.2 Instruction selection**

Support:

- Integer instructions.
- Scalar floating-point instructions.
- Conditional branches.
- Memory operands.
- Address-generation operations.
- Bit manipulation instructions.
- Fused operations when semantically valid.
- Specialized arithmetic sequences.

Recognize x86-64 addressing modes.

For example, prefer a native addressing expression such as:

```
mov rax, [rdi + rsi*8 + 16]
```

instead of explicitly performing all address calculations in separate instructions.

### **9.3 Register allocation**

Implement a target-aware linear-scan allocator initially.

Requirements:

- Separate GPR and floating-point register classes.
- Live-interval analysis.
- Register preferences.
- Spill-cost estimates.
- Call-clobber awareness.
- Register splitting.
- Rematerialization of cheap constants.
- Avoid unnecessary spill/reload pairs.

The allocator must understand the platform ABI.

A call to an external C function can destroy volatile registers, so live values must be allocated accordingly.

### **9.4 Instruction scheduling**

Within each trace:

- Respect data dependencies.
- Reduce dependency-chain latency.
- Avoid unnecessary serialization.
- Schedule independent loads early.
- Avoid excessive instruction-level parallelism that increases register pressure.
- Prefer shorter code when execution costs are comparable.

Do not simply schedule for maximum theoretical instruction-level parallelism. Modern CPU throughput and register pressure must be considered together.

### **9.5 Machine-code assembly**

Use an assembler-generation layer such as DynASM or an equivalent architecture-specific assembly DSL.

DynASM was designed for dynamic code-generation engines and is used by LuaJIT itself
luajit.org+1



Our design should use:

- C for code-generation decisions.
- Assembly templates for optimized machine-code sequences.
- Architecture-specific instruction encoding.
- Explicit relocation handling.
- Label resolution.
- Branch displacement calculation.
- Constant and data-area management.

Do not manually scatter raw machine-code bytes throughout the compiler.

The backend should have one well-defined instruction-emission interface.

### **9.6 Peephole optimization**

Perform a final machine-code optimization pass.

Examples:

- Remove redundant moves.
- Combine address calculations.
- Replace redundant tests.
- Simplify conditional branches.
- Eliminate useless spills.
- Use shorter immediate encodings.
- Remove unnecessary register zeroing.
- Reuse existing condition flags when valid.

This pass must operate with knowledge of flag dependencies and instruction semantics.

## **10. x86-64 microarchitecture optimization**

We should not target an imaginary universal CPU.

Instead, implement a baseline backend and architecture-specific optimization profiles.

### **10.1 CPU feature detection**

Detect:

- SSE2.
- SSE4.1.
- SSE4.2.
- AVX.
- AVX2.
- AVX-512 subsets.
- BMI1.
- BMI2.
- POPCNT.
- LZCNT.
- FMA.

AVX support must also be checked against operating-system state management, including XCR0.

Generate specialized code only when supported.

### **10.2 Optimization tiers**

| Tier        | Target                               |
| ----------- | ------------------------------------ |
| Baseline    | x86-64 with SSE2                     |
| Optimized   | SSE4.1 / SSE4.2 and BMI where useful |
| Advanced    | AVX2 and FMA where appropriate       |
| Specialized | AVX-512 where it demonstrably helps  |

Do not blindly prefer AVX-512. It can increase code size, change operating frequency on certain processors, and provide little benefit for scalar VM execution.

Most ordinary Lua arithmetic is scalar. SIMD is particularly interesting for:

- String comparison.
- Hash-table probing.
- Bulk memory operations.
- Buffer processing.
- Numeric array operations.
- Specialized library operations.

### **10.3 Cache optimization**

Optimize for:

**L1 instruction cache**

- Compact interpreter handlers.
- Avoid excessive superinstructions.
- Keep trace code reasonably compact.

**L1 data cache**

- Compact TValue arrays.
- Predictable object layouts.
- Minimized pointer chasing.

**L2 cache**

- Reasonable trace sizes.
- Efficient table storage.

**LLC**

- Avoid unnecessary object allocation.
- Avoid large numbers of redundant JIT traces.

### **10.4 Branch prediction**

Use specialization and guards to remove repeated dynamic dispatch.

But avoid generating a huge number of rare branches.

The compiler should track branch behavior where practical and use it when deciding trace layout.

Optimize frequently executed paths first.

## **11. Table implementation**

Lua table operations are a major performance concern.

Implement a hybrid table:

1. Dense array section for sequential integer keys.
2. Separate hash section for other keys.
3. Specialized integer-key lookup.
4. Specialized string-key lookup.
5. Fast paths for common table operations.
6. Metamethod fallback.

### **11.1 Array access**

For a positive integer key within the array bounds:

```
index = key - 1
value = array[index]
```

The common JIT-specialized path should ideally need:

- An integer type guard, if not already established.
- A bounds guard, if not already eliminated.
- One native memory load.

### **11.2 Hash access**

Use open addressing with compact control metadata.

Potential layout:

```
CONTROL BYTES
    |
    v
KEY STORAGE
    |
    v
VALUE STORAGE
```

Store short hash fingerprints in control bytes.

On supported CPUs, compare multiple fingerprints using SIMD instructions.

Use a scalar fallback for small tables and targets without useful SIMD support.

Table resizing, tombstone management, deletion, and iteration must preserve the required language semantics.

### **11.3 Inline caches**

JIT-specialized table operations should use guards on the expected table layout.

Where safe, a trace can directly access known slots without invoking the general table lookup implementation.

A structural mutation must invalidate or fail the relevant guard.

## **12. Memory allocator and garbage collector**

### **12.1 Allocation**

Use size-class arenas.

Fast allocation:

```
Request object
     |
     v
Check current arena
     |
     +---- Space available ----> Bump allocate
     |
     +---- No space -----------> Slow allocator
```

The fast path should require very few instructions.

Separate allocation paths for:

- Small strings.
- Tables.
- Functions.
- Userdata.
- Threads.
- Large objects.

Keep per-state allocation state to reduce contention.

### **12.2 Garbage collector**

Use a generational, incremental, non-moving mark-and-sweep collector as the initial design.

Reasons:

- Avoid unpredictable large collection pauses.
- Preserve stable object addresses.
- Reduce full-heap scanning.
- Keep foreign C pointers and FFI references manageable.
- Avoid compulsory pointer rewriting.

Maintain a young generation and an older generation.

Use write barriers and remembered sets to correctly track references from older objects to younger objects.

### **12.3 GC optimization**

Optimize:

- Allocation fast paths.
- Mark-bit lookup.
- Worklist processing.
- Object traversal.
- Sweep operations.
- Root scanning.
- Write barriers.
- Finalizer scheduling.

Use page-level metadata where it improves locality.

Implement a collector budget so routine GC work is spread across execution rather than concentrating into a large pause.

The JIT must cooperate with the collector through explicit safepoints and generated-code stack maps.

GC must know which native registers and stack slots contain live references.

**Never assume that values held only in machine registers are automatically visible to the collector.**

### **12.4 Write barriers**

Keep the common case cheap.

The fast path should quickly establish whether a reference store needs GC bookkeeping.

The slow path handles generation transitions and remembered-set updates.

Do not add expensive barriers to stores that cannot introduce a relevant old-to-young reference.

## **13. C API and FFI**

### **13.1 Lua C API**

Provide the Lua 5.1 C API, including:

- Stack operations.
- Table operations.
- Function calls.
- Protected calls.
- Userdata.
- Metatables.
- Coroutines.
- Registry.
- Error handling.
- Garbage collection controls.

Aim for source and binary compatibility with the standard Lua 5.1 interface, including symbol naming and calling conventions.

Internal runtime structures should remain private.

Test compatibility using independently compiled C modules.

### **13.2 FFI**

Provide an optional FFI system.

The FFI should support:

- C function declarations.
- C structure declarations.
- Native scalar types.
- Pointer types.
- Arrays.
- Structure access.
- Function calls.
- Native memory operations.

The most important performance feature is direct JIT integration.

For example:

```
local ffi = require("ffi")

ffi.cdef[[
    double calculate(double x, double y);
]]

local result = ffi.C.calculate(10.0, 20.0)
```

When the function signature and calling conditions are known, the JIT should generate the appropriate native ABI call directly.

Avoid routing every FFI operation through generic Lua/C API conversion machinery.

LuaJIT's own FFI documentation describes this close integration between native data access, generated code, and C calls.&#x20;

luajit.org



### **13.3 External calls**

The call generator must support:

- System V AMD64.
- Windows x64.
- AArch64 calling conventions.

Handle:

- Register argument passing.
- Stack arguments.
- Return registers.
- Floating-point arguments.
- Structure returns.
- Variadic functions.
- Stack alignment.
- Callee-saved registers.

Complex or unsupported ABI cases should use a verified C fallback.

## **14. Coroutines and concurrency**

### **14.1 Coroutines**

Implement Lua coroutines with resumable execution contexts.

Fast coroutine switching should avoid unnecessary full VM reconstruction.

Where possible, use assembly-assisted context transitions.

Preserve:

- Stack state.
- Program counter.
- Frame chain.
- Upvalues.
- Error state.
- Suspended native-call state where supported.

The coroutine implementation must integrate with JIT deoptimization and garbage collection.

### **14.2 Multithreading**

Do not initially make a single Lua state concurrently mutable.

Use independent VM states for parallel execution.

The initial design provides:

- Independent stacks.
- Independent GC state.
- Per-state JIT caches.
- Per-state allocation arenas.
- Explicit message passing.
- Controlled access to external shared resources.

A future shared immutable code cache can be evaluated separately.

Avoid introducing global locks into ordinary bytecode execution.

## **15. Code cache and executable memory**

JIT-generated code needs a managed executable-memory system.

Requirements:

- Dedicated code-cache regions.
- Trace metadata.
- Relocation records.
- Jump-link metadata.
- Code-size accounting.
- Trace invalidation.
- Cache eviction.
- Fragmentation management.

### **15.1 W^X**

Use write-xor-execute protections.

Where supported, use separate writable and executable mappings of the same backing memory.

Never require simultaneously writable and executable pages for normal JIT operation.

Implement the required instruction-cache synchronization on architectures that need it.

### **15.2 Trace linking**

Prefer linking frequently executed side traces directly to their parent trace through controlled patching or indirection cells.

Do not repeatedly enter a generic dispatcher when a trace-to-trace transition can safely avoid it.

Code modification must be coordinated with executing threads.

For the initial single-state-per-thread model, use immutable published code and carefully controlled patch points.

For future shared execution, add explicit code-publication and synchronization protocols.

### **15.3 Code-cache garbage collection**

Remove:

- Cold traces.
- Invalidated traces.
- Superseded versions.
- Redundant specializations.

Prioritize frequently used code.

Do not simply retain every compiled trace forever.

## **16. Compiler and runtime implementation in C**

Not everything belongs in assembly.

The C implementation should own the complex systems.

| Component                     | Implementation           |
| ----------------------------- | ------------------------ |
| Lexer                         | C                        |
| Parser                        | C                        |
| Bytecode generation           | C                        |
| Bytecode validation           | C                        |
| Prototype management          | C                        |
| Trace recording               | C                        |
| SSA construction              | C                        |
| IR optimizer                  | C                        |
| Register allocator            | C                        |
| Instruction selection         | C                        |
| Code-cache management         | C                        |
| GC algorithm                  | C                        |
| Table slow paths              | C                        |
| String slow paths             | C                        |
| FFI declaration parser        | C                        |
| API                           | C                        |
| Runtime helpers               | C                        |
| Interpreter dispatch          | Assembly                 |
| Interpreter hot handlers      | Assembly                 |
| Call/return paths             | Assembly                 |
| JIT-generated execution       | Native machine code      |
| Specialized low-level helpers | Assembly where justified |

The key distinction:

**C controls the machine. Assembly controls the most important execution paths.**

Writing the entire runtime in assembly would not automatically make it faster. It would create a much larger correctness and maintenance problem, while much of the work is not on the execution hot path.

The JIT backend must also be capable of generating exceptionally good machine code independently of the interpreter's assembly implementation.

## **17. Build system**

### **17.1 Languages**

- C17 for the main implementation.
- GNU/Clang assembler or equivalent platform assembler.
- DynASM-style assembly templates for generated VM code.
- Python or Lua for build-time generators if necessary.

Avoid runtime dependencies on Python or other scripting-language build tools.

### **17.2 Build profiles**

| Profile  | Configuration                   |
| -------- | ------------------------------- |
| Debug    | Assertions, sanitizers, symbols |
| Release  | Optimized C, optimized assembly |
| Profile  | Instrumented performance build  |
| PGO      | Profile-guided optimized build  |
| Native   | CPU-specific binary             |
| Portable | Baseline ISA and C fallbacks    |

Suggested release optimization flags for GCC/Clang:

```
-O3 -flto -fstrict-aliasing -fvisibility=hidden -fno-plt
```

Use profile-guided optimization after representative workload collection.

Avoid enabling `-ffast-math` globally.

Use architecture-specific flags only in the appropriate specialized builds.

Security protections should not be removed merely to gain an unmeasured performance improvement.

### **17.3 Proposed directory layout**

```
luajit/
│
├── include/
│   ├── lua.h
│   ├── luaconf.h
│   ├── lauxlib.h
│   └── lualib.h
│
├── src/
│   ├── frontend/
│   │   ├── lexer.c
│   │   ├── parser.c
│   │   ├── bytecode.c
│   │   └── validate.c
│   │
│   ├── vm/
│   │   ├── state.c
│   │   ├── stack.c
│   │   ├── dispatch.c
│   │   ├── call.c
│   │   └── coroutine.c
│   │
│   ├── interpreter/
│   │   ├── vm_x64.dasc
│   │   ├── vm_a64.dasc
│   │   └── vm_portable.c
│   │
│   ├── jit/
│   │   ├── hotcount.c
│   │   ├── recorder.c
│   │   ├── trace.c
│   │   ├── snapshot.c
│   │   └── link.c
│   │
│   ├── ir/
│   │   ├── ir.c
│   │   ├── types.c
│   │   └── builder.c
│   │
│   ├── opt/
│   │   ├── fold.c
│   │   ├── dce.c
│   │   ├── cse.c
│   │   ├── loop.c
│   │   ├── escape.c
│   │   └── bounds.c
│   │
│   ├── backend/
│   │   ├── lower.c
│   │   ├── regalloc.c
│   │   ├── schedule.c
│   │   ├── x64/
│   │   └── aarch64/
│   │
│   ├── runtime/
│   │   ├── value.c
│   │   ├── object.c
│   │   ├── table.c
│   │   ├── string.c
│   │   ├── gc.c
│   │   └── allocator.c
│   │
│   ├── ffi/
│   │   ├── parser.c
│   │   ├── types.c
│   │   └── call.c
│   │
│   └── api/
│       ├── lua_api.c
│       └── library.c
│
├── tests/
├── benchmarks/
├── tools/
├── build/
└── docs/
```

## **18. Correctness and verification**

Performance does not excuse incorrect execution.

This system has multiple implementations of the same language semantics: the interpreter, JIT, and native calls. They must agree.

### **18.1 Differential testing**

Create a reference interpreter.

For each generated test program:

1. Execute with the reference interpreter.
2. Execute with the optimized interpreter.
3. Execute with the JIT.
4. Compare observable results.
5. Compare errors and side effects.
6. Test behavior under forced guard failures.
7. Repeat with GC stress enabled.

This should cover arithmetic, control flow, tables, metamethods, closures, coroutines, and FFI.

### **18.2 JIT correctness**

Explicitly test:

- Type changes.
- NaN values.
- Infinity.
- Signed zero.
- Integer conversion boundaries.
- Table resizing.
- Metamethod changes.
- Upvalue mutation.
- Recursive functions.
- Side-trace exits.
- Trace invalidation.
- GC during native execution.
- Exceptions during recording.
- Coroutine suspension and resumption.

### **18.3 Assembly verification**

Hand-written assembly requires special attention.

Build tests that compare individual assembly handlers against their C reference implementations.

Test:

- Register preservation.
- Stack alignment.
- Caller/callee-saved register rules.
- Flag behavior.
- Memory boundaries.
- Instruction operand widths.
- Floating-point corner cases.
- Jump displacement calculations.
- Relocation handling.

Disassemble generated code automatically in test builds.

### **18.4 Memory safety**

Use:

- AddressSanitizer.
- UndefinedBehaviorSanitizer.
- MemorySanitizer where available.
- Fuzzing.
- Allocation-failure injection.
- Bytecode validation tests.
- GC stress testing.
- Stack overflow testing.

The JIT must never trust unvalidated bytecode or expose unchecked native memory operations through the ordinary safe Lua execution path.

### **18.5 Important invariants**

1. Interpreter and JIT produce equivalent observable behavior.
2. Every deoptimization snapshot reconstructs a valid interpreter state.
3. Every live GC reference is visible at collector safepoints.
4. No generated code executes from writable-only memory.
5. No invalid instruction operand can cause out-of-bounds VM access.
6. Native calls obey platform ABI rules.
7. All table and string operations preserve Lua semantics.
8. Code-cache eviction never frees code that is still executing.

These invariants should have dedicated tests and assertions, not merely documentation.

## **19. Benchmarking and optimization process**

The benchmark system is part of the architecture.

We need to identify actual bottlenecks rather than optimize whichever instruction happens to look aesthetically pleasing in assembly.

### **19.1 Benchmark categories**

| Category    | Workload                          |
| ----------- | --------------------------------- |
| Arithmetic  | Numeric loops                     |
| Functions   | Lua-to-Lua calls                  |
| Recursion   | Recursive calls                   |
| Tables      | Lookup and insertion              |
| Strings     | Concatenation and comparison      |
| Closures    | Upvalue access                    |
| Objects     | Allocation and collection         |
| Coroutines  | Resume and yield                  |
| FFI         | Native function calls             |
| Mixed       | Real applications                 |
| Compilation | JIT startup and trace compilation |

### **19.2 Hardware measurements**

Use Linux `perf` where available, Windows performance counters, and hardware-specific profiling tools.

Collect:

- Cycles.
- Instructions.
- IPC.
- Branch misses.
- Cache misses.
- Front-end stalls.
- Back-end stalls.
- Allocation counts.
- GC time.
- Trace-compilation time.

Use CPU affinity, warmup, repeated measurements, and controlled benchmark conditions.

Measure both cold execution and steady-state execution.

### **19.3 Optimization rule**

Every optimization must go through:

```
Baseline
   |
   v
Implement
   |
   v
Correctness Tests
   |
   v
Benchmark
   |
   +---- Slower ----> Reject or redesign
   |
   +---- Faster ----> Validate broader workloads
                         |
                         v
                    Keep if beneficial
```

An optimization that improves one arithmetic microbenchmark while making table-heavy applications slower is not automatically a successful optimization.

### **19.4 Compiler-generated assembly inspection**

For performance-critical native traces:

- Inspect disassembly.
- Count instructions.
- Examine register allocation.
- Identify redundant loads.
- Examine branch placement.
- Look for unnecessary spills.
- Check dependency chains.
- Compare alternative code sequences.

We should maintain a collection of golden assembly cases for important operations.

## **20. Development sequence**

The implementation should proceed in dependency order.

| Phase | Deliverable                             |
| ----- | --------------------------------------- |
| 1     | Lua parser and bytecode format          |
| 2     | Portable C reference interpreter        |
| 3     | x86-64 assembly interpreter             |
| 4     | Runtime objects and tables              |
| 5     | Memory allocator and GC                 |
| 6     | Basic hotness detection                 |
| 7     | Trace recorder                          |
| 8     | SSA intermediate representation         |
| 9     | Initial optimizer                       |
| 10    | x86-64 machine-code backend             |
| 11    | Snapshots and deoptimization            |
| 12    | Side traces and trace linking           |
| 13    | Register allocator improvements         |
| 14    | Advanced optimization passes            |
| 15    | FFI integration                         |
| 16    | AArch64 backend                         |
| 17    | Advanced microarchitecture tuning       |
| 18    | Performance and compatibility hardening |

Do not begin by writing thousands of lines of assembly without a working semantic reference.

The C interpreter becomes the correctness oracle for the assembly interpreter and JIT.

## **21. Final architectural priorities**

The following components deserve the largest optimization budgets:

**Priority 1: Native code execution**

Critical

Register allocation, instruction selection, code layout, guards, and native arithmetic.

**Priority 2: Assembly interpreter**

Dispatch, calls, returns, arithmetic, stack operations, and loop handling.

**Priority 3: Tables and memory**

Table accesses, allocations, strings, GC barriers, and object layout.

**Priority 4: JIT compiler**

Trace quality, specialization, optimization, side traces, and compilation overhead.

**Priority 5: Native interface**

C API overhead, FFI calls, data conversion, and ABI handling.

The biggest performance gains will likely come from eliminating unnecessary work rather than finding increasingly exotic CPU instructions.

For example, eliminating a table lookup through specialization is generally more valuable than making the remaining lookup marginally faster.

## **22. Final design decision**

The proposed implementation is a hybrid VM with an assembly-first execution architecture.

Its identity is:

- **C:** Runtime, compiler, optimizer, memory management, and orchestration.
- **Assembly:** Interpreter, critical runtime paths, and architecture-specific helpers.
- **JIT:** Direct native machine-code generation.
- **IR:** SSA-based optimization and machine-level lowering.
- **Execution:** Interpreter for cold paths, native traces for hot paths.
- **Correctness:** A reference interpreter, exact deoptimization, and extensive differential testing.

The most important design choice is the separation between the interpreter and optimizing JIT.

The interpreter gives us low startup costs and a reliable execution fallback. The JIT removes dynamic-language overhead from frequently executed paths. The assembly backend gives us direct control over the execution paths where instruction-level optimization actually matters.

**The end goal is not to have the most assembly. It is to have the least machine work necessary to execute a Lua program correctly.**

That is what we should optimize toward.

## **Reference material**

The following existing LuaJIT materials establish the architectural baseline and implementation techniques:

1. [LuaJIT architecture and overview](https://luajit.org/luajit.html?utm_source=chatgpt.com).
2. [LuaJIT source repository](https://github.com/luajit/luajit?utm_source=chatgpt.com).
3. [DynASM dynamic assembler](https://luajit.org/dynasm.html?utm_source=chatgpt.com).
4. [LuaJIT IR-to-machine-code assembler](https://github.com/LuaJIT/LuaJIT/blob/v2.1/src/lj_asm.c?utm_source=chatgpt.com).
5. [LuaJIT JIT optimization and tuning parameters](https://luajit.org/running.html?utm_source=chatgpt.com).
6. [LuaJIT FFI architecture](https://luajit.org/ext_ffi.html?utm_source=chatgpt.com).
7. [LuaJIT garbage collector implementation](https://github.com/LuaJIT/LuaJIT/blob/v2.1/src/lj_gc.c?utm_source=chatgpt.com).

**Architecture identifier:** `LJ-ARCH-001`\
**Working name:** `LJX`\
**Implementation target:** C + hand-written assembly + native JIT code generation\
**Primary objective:** Maximum measured execution performance without compromising language correctness.
