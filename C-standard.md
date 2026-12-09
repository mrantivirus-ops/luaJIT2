# HPCS-STD-001: High-Performance C and Assembly Engineering Standard

**Version:** 1.1.0  
**Status:** Normative Master Specification  
**Language Foundation:** ISO C23  
**Assembly Model:** GNU Extended Inline Assembly and Standalone Assembly  
**Compiler Profiles:** GCC and Clang/LLVM  
**Primary Architectures:** x86-64 and AArch64  
**Portability Model:** Portable C Foundation with Architecture-Specific Backends  
**Optimization Philosophy:** Maximum Performance  

---

# PART I: FOUNDATIONAL REQUIREMENTS

# 0. Normative Language and Document Authority

## 0.1 Normative terminology

The following terminology is normative:

| Term | Meaning |
|---|---|
| MUST | Absolute requirement |
| MUST NOT | Absolute prohibition |
| REQUIRED | Mandatory for conformance |
| SHOULD | Strong recommendation; deviations require justification |
| SHOULD NOT | Strong discouragement; deviations require justification |
| MAY | Permitted behavior |
| OPTIONAL | Nonmandatory capability |

## 0.2 Document authority

This document is the authoritative HPCS master specification.

It defines the complete engineering requirements for C, compiler extensions, intrinsics, inline assembly, standalone assembly, architecture-specific optimization, formal verification, benchmarking, and certification.

No additional independent specification documents are required for core HPCS conformance.

## 0.3 Requirement identifiers

| Prefix | Domain |
|---|---|
| HPCS-GEN | General engineering |
| HPCS-C | C language |
| HPCS-TYPE | Types and arithmetic |
| HPCS-MEM | Memory and object lifetime |
| HPCS-DATA | Data layout |
| HPCS-ALG | Algorithms and control flow |
| HPCS-SIMD | Vector programming |
| HPCS-ASM | Inline assembly |
| HPCS-SASM | Standalone assembly |
| HPCS-ABI | ABI and linking |
| HPCS-X86 | x86-64 architecture |
| HPCS-A64 | AArch64 architecture |
| HPCS-ISA | Instruction-set specialization |
| HPCS-CPU | Microarchitecture |
| HPCS-CON | Concurrency |
| HPCS-FP | Floating-point |
| HPCS-SEC | Security |
| HPCS-VER | Verification |
| HPCS-BENCH | Benchmarking |
| HPCS-SMT | Solver-assisted optimization |
| HPCS-BUILD | Build system |
| HPCS-CONF | Conformance |

---

# 1. Mission and Fundamental Principles

## 1.1 Primary mission

HPCS defines an engineering standard for producing maximum-performance systems software using C23, compiler intrinsics, inline assembly, and standalone assembly.

The primary objective is:

**Maximize useful computation completed per unit of time on the target hardware, subject to defined behavioral, security, architectural, and physical constraints.**

An implementation MUST optimize the entire execution path:

1. Algorithm selection.
2. Data representation.
3. Input acquisition.
4. Memory allocation.
5. Memory access.
6. Instruction generation.
7. Instruction delivery.
8. Instruction scheduling.
9. Register allocation.
10. Execution.
11. Result production.
12. Result storage or transmission.

## 1.2 Performance hierarchy

| Priority | Objective |
|---|---|
| P0 | Correctness and defined behavior |
| P1 | Maximum useful-work throughput |
| P2 | Minimum latency where required |
| P3 | Maximum execution-resource efficiency |
| P4 | Maximum effective memory throughput |
| P5 | Maximum practical instruction-level parallelism |
| P6 | Maximum practical SIMD utilization |
| P7 | Minimum unnecessary synchronization |
| P8 | Sustained performance |
| P9 | Performance predictability |
| P10 | Efficient binary size |

Correctness is an absolute constraint, not an optimization variable.

## 1.3 No instruction-count worship

The smallest instruction count MUST NOT automatically be treated as the fastest implementation.

Performance evaluation MUST consider:

- Instruction latency.
- Instruction throughput.
- Execution-port utilization.
- Dependency chains.
- Frontend capacity.
- Register pressure.
- Memory access.
- Branch prediction.
- Cache behavior.
- Vector execution.
- Processor frequency behavior.

An implementation with more instructions MAY be faster.

## 1.4 No abstraction prohibition

Abstractions MAY be used.

However, performance-critical abstractions MUST be evaluated for their machine-level cost.

Avoidable indirect calls, allocations, branches, copies, register spills, memory transfers, synchronization, and code-size expansion SHOULD be eliminated.

## 1.5 Hardware-aware engineering

A conforming implementation MUST be optimized for its declared target hardware.

An optimization MUST NOT be assumed to be universally beneficial across processor generations.

---

# 2. Language and Hardware Architecture

## 2.1 Primary language

C23 MUST be the primary source language.

Compiler extensions MAY be used under explicitly declared compiler profiles.

## 2.2 Assembly integration

HPCS recognizes three equally legitimate implementation mechanisms:

**A. C23**

Algorithms, system logic, data structures, interfaces, and portable reference implementations.

**B. Extended inline assembly**

Integrated machine-level operations requiring explicit instruction selection, register constraints, or specialized sequences.

**C. Standalone assembly**

Complete routines, computational kernels, specialized entry points, and architecture-specific implementations requiring independent control over generated machine code.

No implementation layer is automatically superior.

## 2.3 Compiler support

The initial compiler families are:

- GCC.
- Clang/LLVM.

Compiler profiles MUST be maintained independently.

MSVC is outside the initial mandatory compiler profile.

## 2.4 Target architectures

Initial architecture families:

- x86-64.
- AArch64.

Every architecture profile MUST declare its ISA baseline, ABI, object format, and operating-system assumptions.

## 2.5 Portability architecture

The implementation MUST distinguish between:

1. Portable C implementations.
2. Architecture-specific implementations.
3. Runtime-selected implementations.
4. Reference implementations.

Unsupported instruction execution MUST be prevented.

---

# 3. General Engineering Requirements

## 3.1 Source correctness

**HPCS-GEN-001:** All conforming code MUST have defined behavior under its declared language and compiler contracts.

**HPCS-GEN-002:** Undefined behavior MUST NOT be used as an optimization mechanism.

**HPCS-GEN-003:** Implementation-defined behavior affecting correctness or binary compatibility MUST be documented.

**HPCS-GEN-004:** Unspecified behavior MUST NOT be relied upon for correctness.

**HPCS-GEN-005:** Compiler assumptions MUST be supported by the language specification or a documented compiler guarantee.

## 3.2 Source organization

Public interfaces MUST document:

- Parameter requirements.
- Return-value semantics.
- Ownership.
- Lifetime.
- Error behavior.
- Concurrency behavior.
- Alignment requirements.
- Architecture requirements.

Headers MUST be self-contained.

## 3.3 Global state

Global mutable state SHOULD be avoided.

Where used, ownership, initialization, synchronization, and lifetime MUST be defined.

## 3.4 Error handling

Error handling MUST preserve correctness.

Exceptional paths MAY be separated from hot paths, provided required validation is not eliminated.

## 3.5 Resource management

Every resource MUST have an explicit ownership and release policy.

This includes memory, descriptors, handles, threads, locks, mappings, and hardware-specific resources.

---

# 4. C23 Language Requirements

## 4.1 Language baseline

C23 MUST be the primary language baseline.

Every compiler profile MUST declare its language mode.

Extensions MUST be documented and isolated where portability is required.

## 4.2 Prohibited language practices

The following are prohibited:

- Undefined behavior.
- Uninitialized reads.
- Out-of-bounds access.
- Use-after-free.
- Double-free.
- Invalid pointer arithmetic.
- Invalid object lifetime.
- Invalid shifts.
- Unjustified alignment assumptions.
- Uncontrolled signed overflow.
- Invalid aliasing assumptions.
- Data races.
- Reliance on accidental evaluation ordering.

## 4.3 Variable-length arrays

Variable-length arrays MUST NOT be used in the HPCS portable performance profile.

Explicitly bounded storage or managed allocation SHOULD be preferred.

## 4.4 Recursion

Recursion MAY be used outside critical paths.

Performance-critical recursion MUST have a documented maximum depth, bounded stack consumption, and termination argument.

## 4.5 Function pointers

Function pointers MAY be used.

Indirect calls in hot paths MUST be evaluated for branch prediction, inlining, and call overhead.

Where profitable, function selection SHOULD occur during initialization.

## 4.6 Inlining

The compiler SHOULD control ordinary inlining.

Forced inlining attributes MAY be used after machine-code inspection and performance measurement.

The `inline` keyword MUST NOT be treated as a guarantee of inlining.

## 4.7 Macros

Macros MUST NOT introduce uncontrolled side effects or repeated argument evaluation.

Static inline functions SHOULD be preferred when equivalent.

## 4.8 Volatile

`volatile` MUST NOT be used as a general synchronization mechanism.

Its use is permitted for appropriate memory-mapped I/O and other documented observable accesses.

## 4.9 Restrict

`restrict` SHOULD be used where its actual aliasing contract can be guaranteed.

False aliasing guarantees are prohibited.

## 4.10 Type qualifiers

`const`, `volatile`, and `restrict` MUST be used according to their defined semantics.

---

# 5. Types, Arithmetic, and Exact Semantics

## 5.1 Integer types

Fixed-width types MUST be used whenever an exact width is required.

Binary interfaces MUST document width, signedness, endianness, alignment, and representation.

`size_t` SHOULD be used for sizes and indexing where appropriate.

## 5.2 Integer promotions

Integer promotions and usual arithmetic conversions MUST be understood for performance-critical expressions.

Implicit narrowing or signedness changes MUST be reviewed.

## 5.3 Signed overflow

Signed overflow MUST NOT be relied upon.

Where overflow is possible, implementations MUST use checked arithmetic, sufficient width, or another mathematically justified method.

## 5.4 Unsigned arithmetic

Unsigned modular arithmetic MAY be used.

Its intended modulus MUST be documented where wrapping is semantically significant.

## 5.5 Division

Division and remainder operations MUST be evaluated for:

- Operand width.
- Signedness.
- Exceptional cases.
- Latency.
- Throughput.

Strength reduction and reciprocal multiplication MAY be used where equivalent.

## 5.6 Shifts

Shift counts MUST be valid.

Bit manipulation SHOULD use unsigned operands.

## 5.7 Narrowing

Narrowing conversions MUST be explicit where they can change program results.

## 5.8 Bitfields

Bitfields MUST NOT be used for portable binary layouts or hardware register layouts without an explicitly controlled ABI and verified representation.

## 5.9 Exact arithmetic

Algorithms requiring exact results MUST NOT silently substitute approximate arithmetic.

## 5.10 Compiler integer extensions

Extensions such as `__int128` MAY be used under documented compiler and ABI profiles.

---

# 6. Pointers, Aliasing, and Object Lifetime

## 6.1 Pointer validity

Every dereferenced pointer MUST refer to a valid object or subobject with an appropriate lifetime.

## 6.2 Pointer arithmetic

Pointer arithmetic MUST remain within the applicable array object or its permitted one-past position.

The one-past pointer MUST NOT be dereferenced.

## 6.3 Provenance

Implementations MUST preserve valid object and pointer relationships.

Arbitrary integer-to-pointer reconstruction MUST NOT be treated as a portable memory-access mechanism.

## 6.4 Alignment

Every typed access MUST satisfy the applicable alignment requirement.

Alignment assumptions MUST be established through a valid allocation or object-layout contract.

## 6.5 Aliasing

The implementation MUST obey effective-type and applicable aliasing rules.

Arbitrary incompatible-pointer type punning is prohibited.

## 6.6 Unions

Union-based representation conversions MUST be documented against the actual language and implementation profile.

## 6.7 Object lifetime

Objects MUST only be accessed during valid lifetimes.

Allocated storage MUST be used according to C object and effective-type requirements.

## 6.8 Memory copying

Overlapping copies MUST use `memmove` or an equivalent verified implementation.

`memcmp` MUST NOT be substituted for logical structure equality where padding or representation differences matter.

---

# 7. Memory Management

## 7.1 Allocation

Dynamic allocation SHOULD NOT occur in latency-critical inner loops.

Preferred techniques include:

- Preallocation.
- Fixed-capacity storage.
- Arenas.
- Region allocators.
- Object pools.
- Per-thread allocation contexts.
- Specialized allocators.

## 7.2 Allocation failure

Allocation failure MUST have defined behavior.

## 7.3 Alignment

Over-aligned objects MUST use allocation methods guaranteeing the required alignment.

## 7.4 Initialization

Memory MUST be initialized before being read.

## 7.5 Secure clearing

Security-sensitive clearing MUST use a mechanism resistant to compiler elimination.

## 7.6 Stack usage

Stack consumption MUST be bounded in performance-critical routines.

## 7.7 Huge pages

Huge pages MAY be used after evaluating their effect on TLB behavior, allocation, NUMA locality, and sustained throughput.

---

# 8. Data Layout and Cache Engineering

## 8.1 Fundamental requirement

Data structures MUST be designed around actual access patterns.

## 8.2 Layout alternatives

The following MUST be considered where applicable:

- Array of Structures.
- Structure of Arrays.
- Array of Structures of Arrays.
- Packed representations.
- Cache-blocked structures.
- Hot/cold field separation.
- Index-based representations.

## 8.3 Cache locality

Unnecessary cache-line transfers, pollution, writebacks, reloads, and cross-core ownership transfers SHOULD be minimized.

## 8.4 Alignment

Cache-sensitive structures SHOULD use explicit alignment where beneficial.

The cache-line size MUST NOT be assumed to be universal.

## 8.5 False sharing

Shared mutable structures MUST be evaluated for false sharing.

## 8.6 Prefetching

Software prefetching MAY be used.

Prefetch distance, locality, cache pollution, and hardware-prefetch interactions MUST be evaluated.

## 8.7 Non-temporal operations

Streaming operations MAY be used for appropriate workloads.

Their reuse patterns and memory-ordering implications MUST be documented.

## 8.8 Memory bandwidth

Memory-intensive components MUST quantify their data movement.

## 8.9 TLB engineering

Irregular memory access SHOULD be evaluated for page locality and TLB pressure.

---

# 9. Algorithm and Control-Flow Engineering

## 9.1 Algorithmic optimization

Algorithmic improvements MUST be considered before unnecessary local instruction optimization.

## 9.2 Branches

Branching MUST be evaluated using representative workload distributions.

Branchless implementations MUST NOT be presumed universally superior.

## 9.3 Branchless alternatives

Conditional moves, select instructions, masks, predication, and lookup techniques MAY be used after performance evaluation.

## 9.4 Loops

Performance-critical loops MUST be examined for:

- Loop-carried dependencies.
- Loop-invariant computation.
- Vectorization.
- Unrolling.
- Fusion.
- Fission.
- Interchange.
- Software pipelining.
- Memory strides.
- Tail handling.

## 9.5 Unrolling

Unrolling MUST be evaluated for register pressure, code size, frontend throughput, and instruction-cache effects.

## 9.6 Common paths

Common execution paths SHOULD be optimized separately from exceptional paths where beneficial.

## 9.7 Lookup tables

Lookup tables MAY be used, subject to cache and security analysis.

---

# 10. SIMD and Vector Execution

## 10.1 First-class requirement

SIMD MUST be treated as a primary performance capability.

Relevant data-parallel kernels MUST be evaluated for vectorization.

## 10.2 x86 capabilities

Potential features include:

- SSE2.
- SSE4.1.
- SSE4.2.
- AVX.
- AVX2.
- AVX-512 extensions.
- FMA.
- BMI1.
- BMI2.
- POPCNT.
- LZCNT.
- AES-NI.
- PCLMULQDQ.

## 10.3 AArch64 capabilities

Potential features include:

- NEON.
- SVE.
- SVE2.
- Cryptographic extensions.
- Dot-product extensions.
- Atomic extensions.

## 10.4 Vector implementation contracts

Every vector implementation MUST document:

- Vector width.
- Element width.
- Alignment.
- Tail handling.
- Masking.
- ISA requirements.
- Arithmetic semantics.
- Register requirements.

## 10.5 Vector width

Wider vectors MUST NOT automatically be considered faster.

Frequency behavior, dependency chains, tail overhead, memory bandwidth, and register pressure MUST be considered.

## 10.6 Auto-vectorization

Compiler auto-vectorization SHOULD be evaluated before manual replacement.

## 10.7 Manual vectorization

Intrinsics and assembly MAY be used without restriction, subject to correctness.

## 10.8 Scalable vectors

SVE implementations SHOULD use vector-length-agnostic programming when applicable.

---

# 11. Compiler and Machine-Code Engineering

## 11.1 Machine-code inspection

Performance-critical code MUST be inspectable at machine-code level.

## 11.2 Compiler optimization

The implementation MUST consider:

- Constant propagation.
- Dead-code elimination.
- Inlining.
- Devirtualization.
- Loop transformations.
- Strength reduction.
- Register allocation.
- Instruction scheduling.
- Vectorization.
- Interprocedural optimization.
- LTO.
- PGO.

## 11.3 Optimization flags

Compiler optimization configurations MUST be documented per target.

## 11.4 PGO

PGO MAY be used with representative training workloads.

## 11.5 LTO

LTO MAY be used after evaluating its effects on code generation, size, and build characteristics.

## 11.6 Disassembly

Reviewers MUST be able to inspect instruction selection, spills, reloads, branches, dependencies, memory operations, and vector code.

## 11.7 Register pressure

Avoidable spills and reloads MUST be investigated.

## 11.8 Scheduling

Independent operations SHOULD be exposed where legal and useful.

---

# 12. Extended Inline Assembly

## 12.1 Authorization

GNU extended inline assembly is a first-class implementation mechanism.

No arbitrary percentage limit on inline assembly is permitted.

## 12.2 Operand requirements

Inline assembly MUST accurately represent:

- Inputs.
- Outputs.
- Read/write operands.
- Tied operands.
- Early-clobber constraints.
- Register constraints.
- Memory constraints.
- Register clobbers.
- Condition-code effects.
- Control-flow effects.
- Memory effects.

## 12.3 Output operands

Every modified output MUST be represented correctly.

## 12.4 Input operands

Every compiler-visible input MUST be represented.

## 12.5 Register clobbers

All modified registers not represented as outputs MUST be accounted for.

## 12.6 Early clobber

Early-clobber constraints MUST be used where overlap would be incorrect.

## 12.7 Condition codes

Condition-code modification MUST be represented with the appropriate compiler-visible clobber or output.

## 12.8 Memory

Specific memory operands SHOULD be used where practical.

A `"memory"` clobber MUST be used when necessary to communicate otherwise unrepresented memory effects.

## 12.9 Volatile assembly

`asm volatile` MAY prevent elimination of side-effecting assembly.

It MUST NOT be treated as a universal compiler barrier or hardware fence.

## 12.10 Stack pointer

Ordinary inline assembly MUST NOT leave the stack pointer modified when control returns to the compiler.

Untracked stack manipulation is prohibited.

## 12.11 Hidden function calls

Ordinary inline assembly MUST NOT contain hidden function calls.

## 12.12 Control flow

`asm goto` MAY be used where supported and where all control-flow edges are accurately represented.

## 12.13 Dialect

Every assembly unit MUST declare its syntax.

Ambiguous dialect mixing is prohibited.

## 12.14 Verification

Inline assembly MUST receive compiler compatibility testing, constraint review, disassembly inspection, and correctness testing.

---

# 13. Standalone Assembly

## 13.1 Authorization

Standalone assembly is permitted without artificial complexity or usage restrictions.

## 13.2 Interface contract

Every assembly function MUST document:

- Symbol name.
- Architecture.
- Input arguments.
- Output values.
- Register usage.
- Register preservation.
- Condition-code effects.
- Memory effects.
- Stack behavior.
- Alignment.
- ISA requirements.
- ABI.
- Unwind behavior.

## 13.3 Register preservation

All required preserved registers MUST be preserved.

## 13.4 Stack alignment

Stack alignment MUST comply with the platform ABI at every required call boundary.

## 13.5 Red zones

Red-zone use MUST comply with the target ABI and execution environment.

## 13.6 Unwinding

Assembly functions participating in stack unwinding MUST provide appropriate metadata.

## 13.7 Position independence

Relocations and position-independent addressing MUST comply with the declared object format.

## 13.8 Control-flow security

Assembly MUST comply with applicable CET, BTI, shadow-stack, pointer-authentication, and other enabled security requirements.

## 13.9 Optimization

Assembly MAY explicitly control registers, scheduling, loops, vectorization, prefetching, branches, and instruction selection.

## 13.10 Maintenance

Maintained assembly routines MUST have documented machine interfaces and tests.

---

# 14. ABI and Binary Compatibility

## 14.1 ABI declaration

Every binary interface MUST declare the applicable ABI.

Examples include:

- System V AMD64.
- Microsoft x64.
- AArch64 Procedure Call Standard.
- Platform-specific AArch64 variants.

## 14.2 Calling conventions

Argument passing, return values, preserved registers, stack alignment, aggregates, and variadic behavior MUST conform to the declared ABI.

## 14.3 Structure layout

Externally visible structures MUST have documented binary representations.

## 14.4 Symbols

Symbol naming, linkage, and visibility MUST comply with the platform object format.

## 14.5 Linking

LTO and linker optimization MUST NOT invalidate external ABI contracts.

---

# 15. ISA Specialization and Runtime Dispatch

## 15.1 Specialized implementations

Multiple implementations MAY be maintained for different processor capabilities.

## 15.2 Feature detection

Runtime dispatch MUST verify the complete requirements for the selected implementation, including operating-system support for extended architectural state where applicable.

## 15.3 Function multiversioning

Compiler-supported function multiversioning MAY be used.

## 15.4 Initialization

Dispatch initialization MUST be thread-safe.

## 15.5 Unsupported hardware

Unsupported instructions MUST never be executed.

---

# 16. Microarchitecture Engineering

## 16.1 General requirement

Performance-critical routines MUST be evaluated against their actual target microarchitecture.

## 16.2 Frontend

The implementation MUST consider:

- Instruction fetch.
- Instruction-cache capacity.
- Decode throughput.
- Micro-op caches where applicable.
- Branch prediction.
- Fetch alignment.
- Code footprint.

## 16.3 Backend

The implementation MUST consider:

- Execution ports.
- Scheduler capacity.
- Reorder-buffer capacity.
- Execution latency.
- Execution throughput.
- Register pressure.
- Load/store resources.

## 16.4 Instruction-level parallelism

Independent work SHOULD be exposed to reduce unnecessary dependency serialization.

## 16.5 Memory-level parallelism

Memory-bound routines SHOULD expose independent memory requests where practical.

## 16.6 Pipeline stalls

Avoidable frontend, backend, dependency, memory, branch, and synchronization stalls MUST be investigated where relevant.

## 16.7 Execution-port pressure

Execution-port contention SHOULD be evaluated using appropriate target-specific evidence.

## 16.8 Instruction fusion

Documented instruction fusion MAY be exploited.

## 16.9 Frequency behavior

Wide-vector workloads MUST be evaluated for sustained-frequency effects.

---

# 17. Execution Feed Contract

## 17.1 Definition

The Execution Feed Contract (EFC) describes how a component supplies useful work to processor resources.

Every performance-critical component MUST identify relevant feed domains.

## 17.2 Feed domains

**A. Instruction Feed**

Sufficient useful instructions must reach the frontend.

**B. Execution Feed**

Execution resources must have independent operations available.

**C. Data Feed**

Operands must reach execution units efficiently.

**D. Work Feed**

Available processing resources must receive executable tasks.

## 17.3 Starvation

Avoidable instruction, execution, data, and work starvation MUST be investigated.

## 17.4 No artificial saturation

Useless instructions, unnecessary transfers, and arbitrary busy loops MUST NOT be introduced to inflate utilization.

---

# 18. Throughput and Performance Modeling

## 18.1 Workload characterization

Performance-critical components MUST document their input sizes, data distributions, working sets, concurrency, and expected throughput.

## 18.2 Roofline analysis

Computational kernels SHOULD undergo roofline analysis.

P <= min(P_peak, B_memory × I)

Where:

- P is achievable computation performance.
- P_peak is the relevant compute ceiling.
- B_memory is sustainable bandwidth.
- I is arithmetic intensity.

## 18.3 Compute-bound analysis

Compute-bound kernels SHOULD be evaluated for SIMD throughput, scheduling, register pressure, and dependencies.

## 18.4 Memory-bound analysis

Memory-bound kernels SHOULD be evaluated for bandwidth, latency, cache behavior, NUMA placement, and TLB behavior.

## 18.5 Memory-level parallelism

Memory-intensive workloads SHOULD expose independent requests where practical.

## 18.6 One-second throughput accounting

Long-running throughput workloads MUST record useful work completed in one-second intervals.

Reports MUST include average, minimum, peak, and variation in interval throughput.

---

# 19. Concurrency and Multithreaded Engineering

## 19.1 Memory model

Concurrent C code MUST comply with the C memory model.

Data races are prohibited.

## 19.2 Atomic operations

Atomic operations MUST use the weakest ordering proven sufficient.

## 19.3 Lock-free algorithms

Lock-free algorithms MUST document their progress guarantees, alignment, contention, and memory-reclamation strategy.

## 19.4 Synchronization

Unnecessary locks, fences, atomic read-modify-write operations, and queue contention SHOULD be minimized.

## 19.5 Scheduling

Parallel implementations MUST consider task granularity, load balancing, work stealing, affinity, and NUMA locality.

## 19.6 Spinning

Unbounded busy-waiting MUST NOT be used where it can prevent required progress.

## 19.7 False sharing

False sharing MUST be investigated in shared performance-critical structures.

## 19.8 Scaling

Multithreaded components MUST report throughput across relevant worker counts.

---

# 20. Floating-Point Engineering

## 20.1 Numerical contract

Floating-point behavior MUST be documented.

## 20.2 Fast math

Fast-math transformations MUST require an explicitly relaxed numerical profile.

They MUST NOT be enabled globally by default.

## 20.3 FMA

Fused multiply-add MAY be used where its numerical behavior is permitted.

## 20.4 Reproducibility

Numerically sensitive components SHOULD declare whether they require bitwise reproducibility or bounded numerical error.

## 20.5 Denormals

Flush-to-zero and denormals-are-zero behavior MUST be documented where enabled.

---

# 21. Security Engineering

## 21.1 Security foundation

Performance optimizations MUST preserve applicable security requirements.

## 21.2 Memory safety

Memory corruption and invalid accesses are prohibited.

## 21.3 Constant time

Sensitive routines requiring constant-time behavior MUST avoid secret-dependent control flow and memory access patterns.

## 21.4 Speculative execution

Security-sensitive implementations MUST consider relevant speculative-execution exposure.

## 21.5 Control flow

Assembly MUST respect enabled control-flow integrity mechanisms.

## 21.6 Secret handling

Secrets SHOULD avoid unnecessary copies, logs, and dumps.

Secure clearing MUST resist compiler elimination.

---

# 22. Verification and Formal Correctness

## 22.1 Dual obligation

Every performance-critical implementation has two independent verification obligations:

1. Semantic correctness.
2. Performance correctness.

## 22.2 Verification levels

| Level | Minimum requirements |
|---|---|
| V1 | Tests, static analysis, compiler diagnostics |
| V2 | V1, boundary testing, differential testing where applicable, performance regression testing |
| V3 | Critical-property formal verification, independent tests, and review |

## 22.3 Formal verification

V3 components MUST have declared proof obligations.

Methods MAY include theorem proving, SMT solving, model checking, abstract interpretation, bounded model checking, translation validation, and verified reference models.

## 22.4 Proof limitations

Source-level verification MUST NOT automatically be represented as proof of compiler correctness or machine-code equivalence.

## 22.5 Differential testing

Specialized implementations SHOULD be compared with reference implementations.

## 22.6 Randomized testing

Randomized testing SHOULD be used where beneficial and MUST be reproducible when failures are reported.

## 22.7 Fuzzing

Complex input processors SHOULD undergo fuzzing.

## 22.8 Sanitizers

Applicable verification builds SHOULD use AddressSanitizer, UndefinedBehaviorSanitizer, ThreadSanitizer, and other available tools.

Sanitizer runs MUST be separate from normal performance measurements.

## 22.9 Assembly verification

Assembly MUST be verified against its documented register, memory, stack, arithmetic, control-flow, and ABI contract.

---

# 23. Benchmarking and Performance Verification

## 23.1 Baselines

Every H2 and H3 component MUST have a documented benchmark baseline.

## 23.2 Measurements

Relevant metrics include:

- Wall-clock time.
- Cycles.
- Instructions.
- IPC.
- Branch misses.
- Cache misses.
- Memory bandwidth.
- Operations per second.
- Bytes per second.
- Latency distribution.
- Code size.

Unavailable measurements MUST be identified.

## 23.3 Environment

Benchmarks MUST record processor, operating system, compiler, build configuration, ISA, CPU affinity, frequency behavior, thermal conditions, NUMA configuration, and inputs.

## 23.4 Reliability

Comparisons SHOULD use repeated runs, warm-up where applicable, median reporting, and variability analysis.

## 23.5 Sustained performance

Long-running workloads SHOULD be tested for at least 60 seconds after initialization, with repeated independent trials.

## 23.6 Dead-code prevention

Benchmark results MUST depend on observable execution of the measured computation.

## 23.7 Integrity

Benchmark conditions and results MUST NOT be manipulated to conceal regressions or exaggerate improvements.

---

# 24. Build System and Binary Reproducibility

## 24.1 Build profiles

Projects MUST maintain:

1. Correctness/debug profile.
2. Release performance profile.
3. Architecture-specific performance profiles.
4. Verification profile.

## 24.2 Build records

Every release profile MUST identify:

- Compiler and version.
- Language mode.
- Target triple.
- ABI.
- ISA.
- Optimization flags.
- Linker.
- LTO.
- PGO.
- Floating-point policy.
- Assembly dialect.

## 24.3 Diagnostics

Mandatory warning sets SHOULD be treated as errors.

Warnings involving invalid operations, conversions, uninitialized values, and memory behavior MUST NOT be silently suppressed.

## 24.4 Reproducibility

Release builds SHOULD be reproducible.

## 24.5 Binary inspection

Release binaries SHOULD be inspected for unexpected dependencies, ISA requirements, symbol visibility, relocations, and binary growth.

---

# 25. Coding and Review Policy

## 25.1 Formatting

Projects MUST maintain consistent formatting and naming.

## 25.2 Comments

Comments SHOULD explain invariants, architecture assumptions, assembly constraints, and non-obvious optimization decisions.

## 25.3 Assembly reviews

Assembly changes MUST be reviewed by someone competent in the relevant architecture and ABI.

## 25.4 Complexity

Implementation complexity MAY increase to obtain meaningful performance improvements.

Unjustified complexity SHOULD be rejected.

---

# 26. Performance Component Contract

## 26.1 Mandatory contract

Every H3 component MUST have a Performance Component Contract (PCC).

It MUST contain:

| Field | Mandatory |
|---|---|
| Component identifier | Yes |
| Semantic contract | Yes |
| Inputs and outputs | Yes |
| Correctness invariants | Yes |
| Target processors | Yes |
| ABI | Yes |
| ISA requirements | Yes |
| Compiler profiles | Yes |
| Workload specification | Yes |
| Working-set size | Yes |
| Throughput target | Yes |
| Latency target | Where applicable |
| Memory behavior | Yes |
| Dominant bottleneck | Yes |
| Expected resource behavior | Yes |
| Verification level | Yes |
| Benchmark methodology | Yes |
| Regression baseline | Yes |
| Specialized implementations | Yes |
| Known limitations | Yes |

## 26.2 Optimization record

Every substantial optimization SHOULD record its original implementation, replacement, proof evidence, target hardware, compiler settings, disassembly findings, benchmark results, regressions, and acceptance decision.

---

# 27. Optimization Acceptance and Rejection

An optimization MAY be accepted when its semantics, security, verification, and performance requirements are satisfied.

An optimization MUST be rejected when it introduces undefined behavior, violates the ABI, introduces unacceptable races, executes unsupported instructions, fails required verification, or produces no meaningful benefit for its declared workload.

Trade-offs MUST be documented.

---

# 28. Conformance Levels

## 28.1 H1: Strict Foundation

C23 semantics, pointer correctness, defined arithmetic, memory correctness, ABI compliance, diagnostics, and appropriate testing.

## 28.2 H2: Performance Engineered

All H1 requirements plus quantitative contracts, bottleneck analysis, machine-code review, benchmarking, and regression monitoring.

## 28.3 H3: Maximum Performance

All H1 and H2 requirements plus specialized assembly, ISA-specific implementations, execution-feed analysis, machine-level inspection, sustained throughput validation, and V3 verification for designated critical components.

Assembly use alone does not confer H3 status.

---

# 29. Mandatory Implementation Checklists

## 29.1 C correctness

- [ ] C23 mode declared.
- [ ] Defined behavior.
- [ ] No uninitialized reads.
- [ ] Valid pointers and lifetimes.
- [ ] Overflow handled.
- [ ] Shift boundaries checked.
- [ ] Conversions reviewed.
- [ ] Alignment proven.
- [ ] Aliasing requirements satisfied.
- [ ] Data races eliminated.
- [ ] Error behavior defined.

## 29.2 Memory

- [ ] Working set documented.
- [ ] Alignment documented.
- [ ] Cache behavior investigated.
- [ ] Allocation policy defined.
- [ ] Hot/cold data evaluated.
- [ ] AoS/SoA/AoSoA considered.
- [ ] Copying minimized.
- [ ] TLB considered.
- [ ] False sharing evaluated.

## 29.3 Assembly

- [ ] Target ISA declared.
- [ ] Compiler profile declared.
- [ ] Inputs and outputs correct.
- [ ] Constraints correct.
- [ ] Clobbers complete.
- [ ] Condition codes represented.
- [ ] Memory effects represented.
- [ ] Compiler and hardware barriers distinguished.
- [ ] Stack valid.
- [ ] ABI valid.
- [ ] Machine code inspected.
- [ ] Correctness tested.
- [ ] Performance measured.

## 29.4 CPU performance

- [ ] Instruction frontend investigated.
- [ ] Execution resources investigated.
- [ ] Data feed investigated.
- [ ] Work feed investigated.
- [ ] Dependencies investigated.
- [ ] SIMD evaluated.
- [ ] Cache behavior measured.
- [ ] Branch behavior evaluated.
- [ ] Sustained throughput measured.
- [ ] Thermal behavior accounted for.

## 29.5 Verification

- [ ] V1/V2/V3 classification assigned.
- [ ] Semantic contract documented.
- [ ] Boundary tests performed.
- [ ] Differential tests where applicable.
- [ ] Property tests where applicable.
- [ ] Fuzzing where appropriate.
- [ ] Static analysis.
- [ ] Applicable sanitizers.
- [ ] Assembly reviewed.
- [ ] Formal obligations completed.

---

# PART II: IDEAL C ENGINEERING PROFILE

# 30. HPCS-OPT-C: Canonical Maximum-Performance C

## 30.1 Purpose

This chapter defines the HPCS canonical C profile.

The purpose is to establish the highest-quality portable C implementation style that provides the compiler with clear semantics, explicit constraints, and maximum legitimate optimization freedom.

The profile is called **HPCS-OPT-C**.

It is not an assertion that one C program can be universally optimal on every processor.

It defines the preferred foundation from which architecture-specific implementations are produced.

## 30.2 C implementation philosophy

The ideal HPCS C implementation MUST:

1. Express the algorithm directly.
2. Make data dependencies visible.
3. Make legitimate non-aliasing guarantees explicit.
4. Make object sizes and arithmetic semantics clear.
5. Minimize unnecessary abstractions in hot paths.
6. Avoid unnecessary memory traffic.
7. Enable compiler optimization without false assumptions.
8. Preserve portability at declared interface boundaries.
9. Be easy to compare with specialized implementations.
10. Provide a trusted semantic reference for optimized backends.

C MUST describe the intended computation rather than imitate assembly unnecessarily.

## 30.3 Canonical coding rules

### 30.3.1 Explicit types

Performance-sensitive arithmetic MUST use types with suitable, explicitly understood widths.

Types MUST be chosen based on mathematical range, representation requirements, and target behavior.

### 30.3.2 Explicit bounds

Array lengths, capacities, and input limits MUST be explicit.

The compiler SHOULD be given valid compile-time bounds where they are known.

### 30.3.3 Truthful restrict usage

Internal functions SHOULD use `restrict` where non-aliasing is guaranteed.

The contract MUST never be fabricated to force optimization.

### 30.3.4 Static assertions

Compile-time properties SHOULD be verified using C23 static assertions.

Examples include:

- Required type widths.
- Structure size.
- Alignment.
- Array capacity.
- Binary layout.
- Architecture-specific assumptions.

### 30.3.5 Alignment

Alignment MUST be represented explicitly when it is part of an object or function contract.

Compiler alignment assumptions MUST be supported by actual allocation and pointer guarantees.

### 30.3.6 Constant propagation

Constants SHOULD be expressed in forms the compiler can recognize and propagate.

Runtime-computable values SHOULD be hoisted when their invariance is established.

### 30.3.7 Hot-path design

Hot paths SHOULD avoid:

- Dynamic allocation.
- Error formatting.
- Logging.
- Unnecessary indirect calls.
- Unnecessary conversion.
- Repeated invariant computation.
- Redundant bounds calculation.
- Excessive abstraction layers.

Required safety checks MUST NOT be removed without proving their redundancy.

### 30.3.8 Memory access

The C implementation SHOULD express contiguous and predictable accesses directly.

Unnecessary intermediate buffers SHOULD be eliminated.

### 30.3.9 Inlining boundaries

Small internal functions MAY be exposed to inlining.

Large functions MUST NOT be forced inline merely to eliminate calls.

The result MUST be evaluated for code size and register pressure.

### 30.3.10 API design

Hot APIs SHOULD minimize parameter transformations and unnecessary memory ownership transitions.

Public APIs SHOULD be separated from specialized internal kernels where appropriate.

## 30.4 Banned C features

The following table defines the HPCS-OPT-C default prohibitions.

| Feature | Policy | Reason |
|---|---|---|
| Undefined behavior | BANNED | Invalid optimization foundation |
| Uninitialized reads | BANNED | Incorrect semantics |
| Variable-length arrays | BANNED | Unbounded stack behavior |
| Arbitrary pointer type punning | BANNED | Aliasing and lifetime violations |
| Uncontrolled signed overflow | BANNED | Undefined arithmetic behavior |
| Invalid shift counts | BANNED | Undefined behavior |
| Data races | BANNED | Incorrect concurrent semantics |
| `volatile` as synchronization | BANNED | Does not establish concurrency correctness |
| GNU nested functions in portable core | BANNED | Compiler and ABI dependence |
| GNU statement expressions in portable core | BANNED | Nonportable extension |
| Computed goto in portable core | BANNED | Nonportable control flow |
| Bitfields for portable binary layouts | BANNED | Implementation-dependent layout |
| Unverified packed structures | BANNED | Alignment and access hazards |
| Implicit narrowing in critical arithmetic | BANNED | Uncontrolled value changes |
| Unverified union type punning | BANNED | Representation assumptions |

## 30.5 Conditionally restricted C features

The following are not globally prohibited but require justification.

| Feature | Restriction |
|---|---|
| `malloc`/`free` | Prohibited in steady-state hot loops unless specifically justified |
| Recursion | Critical paths require proven bounds |
| Function pointers | Hot-path indirect calls require measurement |
| Variadic functions | Not permitted in computational inner kernels |
| `setjmp`/`longjmp` | Restricted in critical functions and resource-sensitive control flow |
| `volatile` | Restricted to legitimate observable-access contracts |
| `packed` attributes | Must be validated for alignment and performance |
| Atomics | Must have a proven synchronization requirement |
| Compiler builtins | Must be documented by compiler profile |
| Floating fast-math | Requires relaxed numerical profile |
| Manual prefetching | Must be measured |
| Forced inlining | Must be justified by code inspection |
| Global mutable state | Requires ownership and synchronization contract |
| System calls | Prohibited inside pure computational inner kernels |
| Large stack arrays | Require bounded stack analysis |

## 30.6 C features that SHOULD be used appropriately

| Feature | Intended benefit |
|---|---|
| `static inline` | Internal specialization and possible inlining |
| `restrict` | Valid aliasing information |
| `const` | Explicit read-only contracts |
| `_Alignas` / `alignas` | Alignment guarantees |
| `sizeof` | Type-correct size calculations |
| `_Static_assert` / `static_assert` | Compile-time invariants |
| `<stdint.h>` | Fixed-width types |
| `<stdalign.h>` where applicable | Alignment facilities |
| Standard atomics | Defined concurrency semantics |
| Compiler intrinsics | Explicit target instruction access |
| C23 standard attributes | Documented and supported semantic attributes |
| `memcpy` | Defined object-representation copying |
| `memmove` | Defined overlapping copying |

No feature is mandatory merely because it appears in this table.

## 30.7 Canonical optimization procedure

Every HPCS-OPT-C implementation SHOULD undergo:

1. Algorithmic complexity analysis.
2. Input and output range analysis.
3. Object and alignment analysis.
4. Alias analysis.
5. Memory-access analysis.
6. Compiler optimization.
7. Vectorization inspection.
8. Assembly inspection.
9. Benchmarking.
10. Differential verification.

## 30.8 Compiler comparison baseline

Every H3 C implementation MUST be compared against relevant compiler-generated baselines.

The reference matrix SHOULD include:

| Variant | Configuration |
|---|---|
| C-GCC-O2 | GCC optimized baseline |
| C-GCC-O3 | GCC aggressive speed optimization |
| C-Clang-O2 | Clang optimized baseline |
| C-Clang-O3 | Clang aggressive speed optimization |
| C-LTO | Appropriate LTO configuration |
| C-PGO | Representative profile-guided optimization |
| C-TARGET | Architecture-specific target tuning |
| C-INTRINSIC | Manual intrinsic specialization |
| HPCS-ASM | Verified handwritten assembly |

Compiler versions and exact flags MUST be recorded.

GCC documents that `-O3` adds optimization passes beyond `-O2`; neither option guarantees optimal code for every function. Its `-Ofast` profile relaxes standard-compliant semantics and MUST NOT be treated as the default strict HPCS profile. [GCC optimization documentation](https://gcc.gnu.org/onlinedocs/gcc/Optimize-Options.html).

## 30.9 Compiler flag policy

An HPCS release build SHOULD investigate an appropriate combination of:

- C23 language mode.
- `-O3`.
- Target-specific `-march`.
- Appropriate `-mtune`.
- LTO.
- PGO.
- Appropriate alignment and optimization settings.

No global combination MUST be assumed optimal.

`-Ofast` MUST require explicit approval of all affected numerical and concurrency semantics.

Flags that weaken aliasing, overflow, or concurrency assumptions MUST NOT be enabled without a separate semantic analysis.

## 30.10 Ideal C acceptance

A C implementation MUST NOT be declared HPCS-OPT-C complete without:

- Defined semantics.
- Complete input/output contract.
- Valid type and pointer usage.
- Explicit memory requirements.
- Appropriate compiler diagnostics.
- Correctness tests.
- Compiler-output inspection.
- Performance comparison.
- Documented bottleneck analysis.

---

# PART III: ARCHITECTURE-SPECIFIC ASSEMBLY ENGINEERING

# 31. HPCS-ASM-GEN: Common Assembly Requirements

## 31.1 Purpose

This section establishes architecture-independent requirements for handwritten assembly.

Assembly is permitted as a primary implementation mechanism.

Its use MUST be governed by complete machine-state and ABI contracts.

## 31.2 Complete machine-state model

The implementation MUST account for every relevant effect on:

- General-purpose registers.
- Vector registers.
- Predicate registers.
- Condition flags.
- Stack state.
- Memory state.
- Control state.
- Special registers.
- Architectural execution state.

## 31.3 Assembly correctness

Every assembly routine MUST have a defined semantic contract.

The contract MUST identify:

- Valid initial states.
- Input values.
- Modified state.
- Preserved state.
- Output values.
- Memory effects.
- Exceptional behavior.
- Required architectural features.

## 31.4 Assembly optimization objectives

Assembly optimization SHOULD consider the following objectives in order of constraint:

1. Semantic equivalence.
2. ABI compliance.
3. Security compliance.
4. Architectural compatibility.
5. Register pressure.
6. Instruction dependencies.
7. Execution throughput.
8. Memory throughput.
9. Latency.
10. Code footprint.

Performance objectives MAY be reordered to suit a declared workload, but correctness and system constraints MUST remain mandatory.

## 31.5 Instruction restrictions

HPCS MUST distinguish among:

- Globally forbidden instructions.
- Privileged instructions.
- Unsupported instructions.
- Architecturally valid but undesirable instructions.
- Target-specific preferred instructions.

An instruction MUST NOT be banned merely because it is unusual.

Its use MUST be evaluated against target semantics and performance.

## 31.6 Instruction cost

Every candidate instruction sequence MUST be evaluated against:

- Target instruction latency.
- Reciprocal throughput.
- Execution-port requirements.
- Register pressure.
- Memory behavior.
- Code size.
- Dependency effects.

Instruction costs MUST be target-specific.

## 31.7 Assembly and compiler comparison

Assembly MUST be compared against the best relevant compiler-generated alternatives, not just unoptimized C.

## 31.8 Assembly certification

Critical assembly MUST pass correctness verification independently of benchmarking.

---

# 32. HPCS-ASM-X86-64: x86-64 Assembly Profile

## 32.1 Purpose

This section defines the HPCS x86-64 assembly profile.

The profile targets 64-bit x86 processors and supports specialization for different x86-64 microarchitectures.

It MUST NOT assume that all x86-64 processors support identical extensions.

## 32.2 Syntax and tooling

Standalone assembly SHOULD use a consistent documented GNU assembler syntax profile.

Intel or AT&T syntax MAY be selected.

The project MUST NOT ambiguously mix dialects within an assembly unit.

Inline assembly MUST comply with the actual GCC or Clang extended-assembly parser and operand constraints.

The build MUST declare:

- Target architecture.
- ISA baseline.
- ABI.
- Object format.
- Assembly syntax.
- Required processor extensions.

## 32.3 Register model

The implementation MUST understand the available register classes:

**General-purpose registers:**

- RAX.
- RBX.
- RCX.
- RDX.
- RSI.
- RDI.
- RBP.
- RSP.
- R8 through R15.

**Instruction pointer:**

- RIP.

**Condition state:**

- RFLAGS.

**Vector registers:**

- XMM.
- YMM.
- ZMM, when the relevant ISA is supported.

**Mask registers:**

- K-registers, where supported.

Every assembly function MUST follow its declared ABI's register preservation rules.

## 32.4 ABI profiles

The project MUST identify its applicable ABI.

Relevant profiles include:

- System V AMD64 ABI.
- Microsoft x64 ABI.

The following MUST NOT be assumed interchangeable:

- Argument registers.
- Preserved registers.
- Vector register preservation.
- Shadow-space requirements.
- Stack alignment.
- Red-zone availability.
- Variadic calling behavior.

## 32.5 Required instruction families

The architecture profile MUST maintain verified instruction families appropriate to its minimum ISA.

The following families SHOULD be considered.

| Category | Relevant instructions |
|---|---|
| Data movement | MOV, MOVZX, MOVSX, MOVSXD, CMOV |
| Arithmetic | ADD, SUB, ADC, SBB, IMUL, MUL |
| Address calculation | LEA |
| Logic | AND, OR, XOR, NOT |
| Shifts | SHL, SHR, SAR, SHRD, SHLD |
| Comparison | CMP, TEST |
| Conditional execution | CMOVcc, SETcc |
| Branching | JMP, Jcc, CALL, RET |
| Bit manipulation | ANDN, BEXTR, BZHI, PDEP, PEXT, BLSI, BLSMSK, BLSR |
| Bit counting | POPCNT, LZCNT, TZCNT |
| Byte manipulation | BSWAP |
| SIMD | SSE, AVX, AVX2, AVX-512 as supported |
| Fused arithmetic | FMA |
| Atomic access | LOCK-prefixed operations and supported atomic instructions |
| Vector crypto | AES-NI, PCLMULQDQ where appropriate |
| Memory access | MOV, MOVDQA, MOVDQU, VMOV variants and appropriate loads/stores |

These instructions are candidates, not mandatory universal choices.

## 32.6 Baseline instruction policy

Every baseline implementation MUST restrict itself to its declared baseline ISA.

An architecture-specific backend MAY use additional features after verified dispatch.

## 32.7 Prohibited and restricted instructions

### 32.7.1 Globally prohibited contexts

The following are prohibited in ordinary user-mode HPCS code unless an explicit operating-system or privileged-code profile permits them:

- CLI.
- STI.
- HLT.
- Privileged control-register operations.
- Unapproved privileged MSR operations.
- Unapproved port I/O.
- Other privileged or undefined operations.

Executing unsupported or invalid encodings is prohibited.

### 32.7.2 Restricted instructions

| Instruction or family | Policy |
|---|---|
| x87 | Prohibited in the standard floating-point profile unless explicitly required |
| MMX | Prohibited in new general-purpose implementations unless justified by legacy interoperability |
| LOOP/LOOPE/LOOPNE | Restricted in hot loops; requires target-specific evidence |
| CPUID | Restricted to feature detection and appropriate system interfaces |
| RDTSC/RDTSCP | Restricted to carefully specified timing and measurement |
| SYSCALL | Restricted to operating-system interface code |
| LFENCE/MFENCE/SFENCE | Must serve a documented ordering or security purpose |
| PAUSE | Restricted to justified spin-wait loops |
| LOCK-prefixed instructions | Must implement a required atomic operation |
| AVX-512 | Requires feature and OS-state verification and performance comparison |

### 32.7.3 No artificial fencing

Memory fences MUST NOT be inserted simply because assembly code modifies memory.

Their necessity MUST derive from a documented ordering or security contract.

## 32.8 Register engineering

The implementation MUST evaluate:

- Register lifetime.
- Live ranges.
- Spilling.
- Reloading.
- Register reuse.
- Caller/callee preservation.
- Vector register pressure.
- Temporary register requirements.

## 32.9 Partial-register behavior

Code SHOULD avoid unnecessary partial-register dependencies.

The implementation MUST understand x86-64 zero-extension behavior of 32-bit general-purpose register writes.

Partial-register sequences MUST be evaluated against the target microarchitecture.

## 32.10 Arithmetic optimization

The implementation SHOULD consider:

- LEA-based address/arithmetic transformations.
- Immediate arithmetic.
- Fused operations.
- BMI instructions.
- POPCNT and leading/trailing-zero operations.
- Strength reduction.
- Carry-chain optimization.
- Multiplication alternatives.

No instruction replacement MUST be assumed beneficial without target-specific analysis.

## 32.11 Branch optimization

The implementation SHOULD consider:

- Conditional branches.
- Conditional moves.
- SETcc.
- Bit masks.
- Branch layout.
- Fall-through paths.
- Macro-fusion where supported.

Selection MUST depend on workload distributions and target architecture.

## 32.12 SIMD optimization

The implementation MUST consider the appropriate SIMD implementation from its available ISA levels.

Wider vector code MUST be evaluated for:

- Frequency changes.
- Execution throughput.
- Vector register pressure.
- Memory bandwidth.
- Tail handling.
- Code size.

When mixing AVX and legacy SSE code, AVX-to-SSE transition behavior MUST be evaluated. `vzeroupper` MAY be needed for affected target processors, but MUST NOT be inserted indiscriminately.

## 32.13 Memory optimization

x86 implementations SHOULD evaluate:

- Load and store forms.
- Alignment.
- Address-generation pressure.
- Store forwarding.
- Cache behavior.
- Non-temporal access.
- Prefetching.
- Memory-level parallelism.

## 32.14 Stack engineering

Stack manipulation MUST respect the selected ABI.

The implementation MUST account for:

- Required alignment.
- Return-address placement.
- Red-zone rules.
- Shadow space where required.
- Preserved registers.
- Unwind metadata.

## 32.15 x86-64 assembly optimization process

Every H3 x86 routine MUST undergo:

1. Baseline C compilation.
2. GCC disassembly inspection.
3. Clang disassembly inspection.
4. Relevant intrinsic implementation comparison.
5. Register and dependency analysis.
6. ISA-specific candidate generation.
7. Formal or differential equivalence verification.
8. Static scheduling analysis where available.
9. Actual hardware benchmarking.
10. Sustained-performance comparison.

## 32.16 x86-64 acceptance

A handwritten x86 implementation MUST beat or provide another documented advantage over the best applicable compiler-generated implementation.

A shorter instruction sequence alone is insufficient.

---

# 33. HPCS-ASM-AARCH64: AArch64 Assembly Profile

## 33.1 Purpose

This section defines the HPCS AArch64 assembly profile.

It targets 64-bit AArch64 execution and permits specialization for different processor generations and optional extensions.

## 33.2 Syntax and tooling

Standalone assembly SHOULD use a consistent GNU assembler syntax profile.

The project MUST declare:

- Architecture level.
- Target extensions.
- ABI.
- Object format.
- Assembler syntax.
- Platform assumptions.

## 33.3 General-purpose register model

AArch64 provides the general-purpose register naming convention:

- X0-X30 for 64-bit access.
- W0-W30 for 32-bit access.
- SP for stack pointer.
- XZR/WZR for the zero register.

The implementation MUST understand that writes through W registers zero-extend the corresponding 64-bit register.

SP MUST NOT be treated as an unrestricted ordinary general-purpose register.

## 33.4 Special registers

The architecture-specific register model includes:

- PC behavior.
- NZCV condition flags.
- Link register.
- Frame pointer where used.
- Stack pointer.
- System registers where the execution environment permits access.

## 33.5 SIMD and scalable vector registers

The implementation MAY use:

- V0-V31 for Advanced SIMD and floating-point operations.
- Z0-Z31 for SVE.
- P0-P15 for SVE predicates.
- Additional architecture-defined vector state where supported.

The ABI's preservation requirements MUST be followed.

## 33.6 ABI engineering

The declared AArch64 ABI MUST determine:

- Argument passing.
- Return-value behavior.
- Preserved registers.
- Stack alignment.
- Frame conventions.
- Vector-state preservation.
- Platform-reserved registers.
- Variadic argument behavior.

The project MUST NOT assume one AArch64 ABI covers every operating system.

## 33.7 Register restrictions

### 33.7.1 X18

X18 MUST NOT be used as an ordinary scratch register in portable AArch64 assembly.

Its treatment MUST follow the selected platform ABI because some platforms reserve it.

### 33.7.2 X16 and X17

X16 and X17 are intra-procedure-call temporary registers in relevant ABI conventions.

They MUST NOT be assumed to preserve values across calls, veneers, or linker-generated sequences.

### 33.7.3 X29 and X30

Frame-pointer and link-register usage MUST comply with the declared ABI and unwinding requirements.

### 33.7.4 Stack pointer

SP manipulation MUST preserve the required stack alignment and ABI rules.

## 33.8 Required instruction families

The following families SHOULD be considered for relevant workloads.

| Category | Relevant instructions |
|---|---|
| Arithmetic | ADD, SUB, ADDS, SUBS, ADC, SBC |
| Multiply | MUL, MADD, MSUB, SMULL, UMULL |
| Division | SDIV, UDIV |
| Logic | AND, ORR, EOR, BIC, ORN |
| Bit manipulation | UBFM, SBFM, BFM, EXTR |
| Conditional selection | CSEL, CSINC, CSINV, CSNEG |
| Comparison | CMP, CMN, TST |
| Conditional branching | B.cond, CBZ, CBNZ, TBZ, TBNZ |
| Ordinary branching | B, BL, BR, BLR, RET |
| Memory access | LDR, STR, LDP, STP, LDUR, STUR |
| Atomic access | LDAR, STLR, LDAXR, STLXR, CAS and applicable LSE operations |
| SIMD | NEON vector instructions |
| Scalable SIMD | SVE and SVE2 operations |
| Floating point | FADD, FSUB, FMUL, FDIV, FMLA and relevant conversion operations |
| Cryptography | AES, SHA, PMULL and supported crypto extensions |
| Prefetching | PRFM where beneficial |
| Barriers | DMB, DSB, ISB where required |

The implementation MUST select instructions according to its declared feature set.

## 33.9 Prohibited and restricted operations

### 33.9.1 Privileged operations

Privileged instructions and unauthorized system-register accesses MUST NOT be used in ordinary user-mode routines.

### 33.9.2 Reserved registers

Platform-reserved register conventions MUST be respected.

### 33.9.3 Unnecessary barriers

DMB, DSB, and ISB MUST NOT be inserted without a documented ordering, synchronization, or execution-context requirement.

### 33.9.4 Fixed SVE assumptions

Scalable vector implementations MUST NOT assume an unsupported fixed vector length.

### 33.9.5 Exclusive-access loops

Exclusive load/store loops MAY be used for supported atomic algorithms.

Where Large System Extensions (LSE) are available, the appropriate LSE implementation SHOULD also be evaluated.

The LSE version MUST NOT automatically be assumed faster in every contention scenario.

### 33.9.6 Unsupported extensions

SVE, SVE2, LSE, cryptographic extensions, and optional features MUST be checked before execution.

## 33.10 Arithmetic optimization

AArch64 implementations SHOULD consider:

- Immediate forms.
- Combined multiply-accumulate operations.
- Extended and shifted operands.
- Bitfield extraction and insertion.
- Conditional selection.
- Carry-chain operations.
- Address-generation forms.
- Register-offset accesses.

## 33.11 Conditional execution

Branches and conditional-selection instructions MUST be compared where relevant.

CSEL is not automatically superior to a predictable branch.

## 33.12 Memory optimization

The implementation SHOULD consider:

- LDR/STR access forms.
- Pair loads and stores.
- Addressing modes.
- Alignment.
- Cache-line utilization.
- Prefetch hints.
- Memory-level parallelism.
- NUMA placement.

## 33.13 SIMD optimization

NEON SHOULD be evaluated for suitable data-parallel workloads.

SVE and SVE2 MAY be used for scalable-vector implementations.

Predication SHOULD be exploited where it reduces unnecessary control flow or improves vector utilization.

## 33.14 Memory ordering

Acquire, release, and sequentially consistent behavior MUST be implemented using the appropriate architectural operations and language-level contracts.

Hardware barriers MUST NOT be confused with C language synchronization.

## 33.15 Relocation and addressing

Address construction MUST use appropriate relocations and position-independent conventions.

ADRP and related address-generation sequences MUST comply with linker and object-format requirements.

## 33.16 AArch64 assembly optimization process

Every H3 AArch64 routine MUST undergo:

1. Baseline C compilation.
2. GCC disassembly inspection.
3. Clang disassembly inspection.
4. NEON comparison where relevant.
5. SVE comparison where supported.
6. Register and dependency analysis.
7. Address-generation analysis.
8. Assembly candidate generation.
9. Equivalence verification.
10. Static performance analysis where available.
11. Actual hardware benchmarking.
12. Sustained-performance comparison.

## 33.17 AArch64 acceptance

Handwritten assembly MUST demonstrate correct behavior and a meaningful advantage over the best applicable compiler-generated implementation, or document another necessary architectural benefit.

---

# PART IV: SOLVER-ASSISTED SUPEROPTIMIZATION

# 34. HPCS-SMT: Formal Solver and Superoptimization Architecture

## 34.1 Purpose

HPCS introduces solver-assisted optimization.

The purpose is to use formal reasoning to discover and validate transformations that compilers or human developers may overlook.

The optimizer MUST distinguish between three separate problems:

1. Candidate generation.
2. Semantic equivalence.
3. Performance evaluation.

An SMT solver is not itself a complete program optimizer.

A candidate-generation and cost-modeling framework MUST be built around it.

## 34.2 Solver selection

The primary solver configuration is:

| Solver | Role |
|---|---|
| Z3 | Primary constraint solving and optimization |
| Bitwuzla | Independent bit-vector and floating-point solver |
| cvc5 | Additional independent verification backend |

### 34.2.1 Z3

Z3 MUST be the primary SMT engine.

It SHOULD handle:

- Fixed-width bit-vector expressions.
- Arithmetic constraints.
- Register-state constraints.
- Instruction selection constraints.
- Equivalence formulas.
- Candidate optimization objectives.
- Model generation.

Z3's Optimize interface MAY be used for bounded instruction-selection objectives.

### 34.2.2 Bitwuzla

Bitwuzla MUST be supported as an independent verification backend for appropriate bit-vector, floating-point, array, and related theories.

It SHOULD be used to independently check important equivalence obligations.

### 34.2.3 cvc5

cvc5 MAY be used for independent checking and theories beyond the primary fixed-width machine-state model.

### 34.2.4 Solver agreement

For designated critical transformations, projects SHOULD request independent confirmation from a second solver.

A disagreement MUST trigger investigation.

An `unknown`, timeout, or incomplete result MUST NOT be treated as proof.

## 34.3 Solver correctness boundaries

SMT correctness depends on:

- The correctness of the encoding.
- The completeness of the modeled semantics.
- The soundness of the solver.
- The assumptions supplied to the solver.

A proof over an incorrect instruction model is not a proof of machine-code correctness.

A solver result MUST NOT be represented as verifying properties absent from its model.

## 34.4 Superoptimizer architecture

HPCS defines the following pipeline:

**Stage 1: Source and machine capture**

Capture the existing C implementation or assembly routine.

**Stage 2: Semantic extraction**

Create a formal representation of inputs, outputs, arithmetic, register state, flags, and memory effects.

**Stage 3: Reference normalization**

Construct an intermediate semantic form with explicit bit widths and defined behavior.

**Stage 4: Candidate generation**

Generate alternative expressions, instruction sequences, scheduling choices, and register assignments.

**Stage 5: Constraint construction**

Encode semantic and architectural constraints in SMT.

**Stage 6: Candidate search**

Use bounded enumeration, synthesis, stochastic search, or other controlled exploration.

**Stage 7: Equivalence checking**

Prove candidate equivalence or identify a counterexample.

**Stage 8: Cost estimation**

Evaluate candidate instruction count, dependency depth, approximate throughput, resource pressure, register requirements, and code size.

**Stage 9: Candidate filtering**

Discard candidates that fail correctness or declared resource constraints.

**Stage 10: Real-hardware benchmarking**

Benchmark surviving candidates.

**Stage 11: Acceptance**

Retain only independently verified candidates that satisfy performance requirements.

## 34.5 Formal instruction semantics

The optimizer MUST maintain architecture-specific instruction semantics.

For x86-64, the model MUST account for relevant:

- Register widths.
- Partial-register behavior.
- Zero extension.
- Flags.
- Memory effects.
- Addressing modes.
- Instruction feature requirements.
- Architectural exceptions where relevant.

For AArch64, the model MUST account for:

- W/X register relationships.
- NZCV flags.
- Memory effects.
- Register width.
- Conditional execution.
- Vector state.
- Predicate state.
- Required ISA extensions.
- Architectural exceptions where relevant.

## 34.6 Instruction grammar

The superoptimizer MUST use an explicit candidate instruction grammar.

The grammar MUST be target-specific.

It MUST NOT generate instructions unsupported by the declared architecture profile.

The grammar SHOULD distinguish:

- Arithmetic instructions.
- Logical instructions.
- Bit manipulation.
- Data movement.
- Address generation.
- Conditional execution.
- Branching.
- SIMD.
- Memory operations.
- Atomic operations.

Instruction grammar complexity MAY be increased incrementally.

## 34.7 Search scope

Initial mandatory solver-assisted optimization scope SHOULD be straight-line register-only code.

Later search profiles MAY support:

- Multiple basic blocks.
- Control flow.
- Loops.
- Memory operations.
- SIMD.
- Flags.
- Atomic operations.

Memory and concurrency transformations MUST account for the relevant memory model and architectural behavior.

## 34.8 Objective functions

The solver SHOULD optimize multiple objectives.

Suggested lexicographic objective order:

1. Satisfy semantic equivalence.
2. Satisfy architecture constraints.
3. Satisfy ABI constraints.
4. Satisfy register constraints.
5. Minimize estimated critical-path latency.
6. Minimize estimated throughput cost.
7. Minimize memory traffic where relevant.
8. Minimize code size.
9. Minimize unnecessary instructions.

The exact objective ordering MUST be workload-dependent.

The estimated cost model MUST NOT be treated as actual hardware performance.

## 34.9 Hardware cost modeling

The superoptimizer SHOULD maintain architecture-specific cost models.

These MAY include:

- Instruction latency.
- Reciprocal throughput.
- Execution-port usage.
- Dependency effects.
- Register pressure.
- Load/store pressure.
- Branch behavior.
- Code size.

Cost models MUST be versioned and associated with a target microarchitecture.

Actual hardware measurement MUST remain the final performance authority.

## 34.10 Candidate verification

For a candidate implementation:

The verifier MUST compare the complete modeled outputs and relevant architectural state.

Where the routine modifies flags, those flag effects MUST be included if observable under its contract.

Where memory is accessed, the verifier MUST account for relevant addresses, widths, ordering, and observable writes.

The verifier MUST NOT ignore state merely because an implementation does not normally use it.

## 34.11 Counterexamples

A satisfiable inequivalence query SHOULD produce a counterexample.

Counterexamples MUST be retained as regression tests where applicable.

They SHOULD be used to improve candidate generation and semantic modeling.

## 34.12 Unknown results

Solver timeout, resource exhaustion, or `unknown` MUST NOT be treated as successful equivalence verification.

The original verified implementation MUST remain the default.

## 34.13 Loop optimization

A bounded unrolling proof MUST NOT automatically be represented as an unbounded loop-equivalence proof.

General loop transformations SHOULD use:

- Inductive invariants.
- Loop abstraction.
- Ranking functions where termination matters.
- Appropriate transition-system reasoning.
- Translation validation.

## 34.14 Offline optimization

The HPCS superoptimizer SHOULD operate offline during development or build optimization.

SMT solver execution MUST NOT be required during ordinary runtime execution unless the application explicitly implements a separate runtime synthesis system.

Accepted results MUST be checked into the source or generated build artifacts with their verification records.

## 34.15 Existing tool integration

The following tools MAY provide useful implementation or research foundations:

| Tool | HPCS role | Limitation |
|---|---|---|
| Z3 | Primary SMT engine | Not a complete superoptimizer |
| Bitwuzla | Independent bit-vector checking | Requires an external search framework |
| cvc5 | Independent SMT checking | Not a complete machine-code optimizer |
| Alive2 | LLVM transformation validation | Not a universal binary equivalence verifier |
| Souper | Historical LLVM IR superoptimization research | Original repository is archived |
| STOKE | x86-64 stochastic superoptimization research | Experimental, not a universal production system |
| llvm-mca | Static scheduling and resource-pressure analysis | Depends on available processor scheduling models |

The HPCS implementation SHOULD integrate Alive2 for applicable LLVM IR transformation validation.

Alive2's interprocedural limitations MUST be respected.

STOKE MAY be used as an x86-64 research reference, but MUST NOT be adopted as the complete HPCS optimization architecture.

Souper MUST NOT be treated as the required maintained production foundation.

## 34.16 Solver-assisted optimization acceptance

A solver-generated candidate MUST NOT be accepted until:

- Its semantic model is reviewed.
- Equivalence succeeds.
- Required independent checking succeeds.
- Architecture constraints are satisfied.
- ABI constraints are satisfied.
- Correctness regression tests pass.
- Relevant hardware benchmarks pass.
- Performance improvement is demonstrated.

---

# PART V: COMPILER COMPARISON AND OPTIMIZATION METHODOLOGY

# 35. HPCS Compiler and Assembly Competition Protocol

## 35.1 Purpose

Every H3 performance-critical routine MUST be eligible for comparison among multiple implementations.

The comparison MUST include the best relevant compiler-generated output.

## 35.2 Mandatory implementation candidates

Where applicable, the following candidates SHOULD be evaluated:

| ID | Candidate |
|---|---|
| C1 | GCC optimized C |
| C2 | Clang optimized C |
| C3 | GCC with LTO |
| C4 | Clang with LTO |
| C5 | GCC with PGO |
| C6 | Clang with PGO |
| C7 | Compiler intrinsics |
| C8 | Solver-optimized intermediate representation |
| C9 | Handwritten inline assembly |
| C10 | Handwritten standalone assembly |

Not every candidate is required when the target or project makes it inapplicable.

## 35.3 Fair comparison requirements

Every candidate MUST implement the same semantic contract.

Comparisons MUST account for:

- Input distribution.
- Output requirements.
- Error behavior.
- Memory behavior.
- Alignment.
- ISA.
- ABI.
- Threading.
- Compiler version.
- Build flags.
- Measurement methodology.

## 35.4 Function-call overhead

Standalone assembly MUST be benchmarked using an appropriate harness.

The benchmark MUST distinguish:

- Actual API-level operation cost.
- Function-call overhead.
- Inner-kernel throughput.

The comparison MUST NOT selectively exclude overhead from only one candidate.

## 35.5 Static analysis

Generated code SHOULD undergo static performance analysis.

`llvm-mca` MAY be used to estimate IPC and resource pressure for supported LLVM scheduling models.

Its estimates MUST be treated as model-dependent, not as substitutes for real hardware benchmarks. See the [LLVM llvm-mca documentation](https://llvm.org/docs/CommandGuide/llvm-mca.html).

## 35.6 Actual hardware

Final acceptance MUST use actual target hardware whenever deployment hardware is available.

Simulation or static modeling alone MUST NOT certify maximum-performance status.

## 35.7 Compiler baseline retention

The fastest accepted implementation MUST be compared against retained compiler baselines during major changes.

A newer compiler version MUST NOT automatically be presumed faster.

## 35.8 Compiler regression

Compiler upgrades MUST trigger appropriate performance regression testing for critical routines.

## 35.9 Assembly superiority

Assembly MUST NOT be accepted as superior based solely on source-level appearance, instruction count, or developer intuition.

---

# PART VI: PERFORMANCE CERTIFICATION

# 36. HPCS Conformance and Certification

## 36.1 H1: Strict Foundation

Requires:

- C23 semantic correctness.
- Correct memory and pointer usage.
- Correct arithmetic.
- Defined ABI behavior.
- Appropriate diagnostics.
- Appropriate tests.

## 36.2 H2: Performance Engineered

Requires H1 plus:

- Workload contracts.
- Cache and data-layout analysis.
- Compiler comparisons.
- Performance baselines.
- Bottleneck classification.
- Regression tracking.

## 36.3 H3: Maximum Performance

Requires H2 plus:

- Architecture-specific implementations where beneficial.
- Assembly capability.
- Machine-code inspection.
- Instruction-level analysis.
- Register-pressure analysis.
- Execution-feed analysis.
- Data-feed analysis.
- Sustained benchmark validation.
- Formal verification of designated critical components.
- Complete performance component contracts.

## 36.4 H3 optimization certification

A critical component MUST demonstrate:

- Defined semantics.
- Appropriate C reference or an equivalent verified semantic model.
- Compiler baselines.
- Assembly or specialized backend where beneficial.
- Formal or differential equivalence verification.
- Architecture compliance.
- Measured performance.
- Sustained workload results.
- Regression coverage.

## 36.5 Certification is workload-specific

An implementation MUST NOT claim universal maximum performance based on one processor or benchmark.

The certification MUST identify:

- Processor.
- ISA.
- Compiler.
- ABI.
- Workload.
- Build configuration.
- Measurement conditions.

---

# PART VII: REQUIRED ARTIFACTS AND GOVERNANCE

# 37. Standard Project Artifacts

Every HPCS-conforming project MUST maintain:

1. Language profile.
2. Compiler profiles.
3. Architecture profile.
4. ABI specification.
5. Build configurations.
6. Component semantic contracts.
7. Verification classifications.
8. Performance Component Contracts for H3 components.
9. Benchmark records.
10. Performance regression baselines.
11. Assembly interface declarations.
12. Solver verification results where used.
13. Required formal verification artifacts.
14. Release conformance records.

## 37.1 Traceability

Requirements MUST be traceable to affected components.

## 37.2 Exceptions

Exceptions MUST identify:

- Requirement.
- Component.
- Technical justification.
- Correctness implications.
- Performance implications.
- Security implications.
- Approval.
- Review conditions.

Mandatory requirements may only be waived where an explicit exception mechanism exists.

## 37.3 Versioning

The standard uses semantic versioning.

Major changes alter compatibility or architecture.

Minor changes introduce compatible requirements or capabilities.

Patch changes correct or clarify requirements.

---

# 38. Final Normative Declaration

HPCS is a maximum-performance C23 and Assembly engineering standard.

Its governing commitments are:

1. C23 is the primary systems programming language.
2. Inline and standalone assembly are unrestricted implementation options subject to complete contracts.
3. GCC and Clang/LLVM are supported compiler families.
4. x86-64 and AArch64 have dedicated assembly profiles.
5. Portable C and specialized machine-code backends coexist.
6. Maximum practical performance is the primary optimization objective.
7. Generated machine code is subject to inspection.
8. Memory hierarchy and execution resources are first-class engineering concerns.
9. Useful-work throughput is prioritized over superficial utilization.
10. Critical components have explicit correctness and performance contracts.
11. Formal verification is mandatory for designated critical properties.
12. Empirical validation remains mandatory.
13. Sustained performance matters.
14. Security cannot be discarded for performance.
15. Every major optimization requires evidence.
16. Undefined behavior is never an optimization strategy.
17. Assembly must accurately describe all compiler-visible effects.
18. C implementations must preserve a reliable semantic reference.
19. Architecture-specific assembly must comply with its target ABI and ISA.
20. Solver-generated candidates must be independently validated.
21. Compiler-generated code remains a serious performance competitor.
22. Real hardware measurements are the final performance authority.

**Ultimate requirement:**

A conforming HPCS implementation MUST maximize useful work delivered to and completed by the target processor while preserving its semantic, security, architectural, and physical constraints.

It MUST identify avoidable resource starvation, eliminate unnecessary computation and data movement, exploit available hardware capabilities, and validate accepted optimizations through independent correctness evidence and sustained performance measurement.

---

# APPENDIX A: CORE TERMINOLOGY

| Term | Definition |
|---|---|
| EFC | Execution Feed Contract |
| PCC | Performance Component Contract |
| ILP | Instruction-Level Parallelism |
| MLP | Memory-Level Parallelism |
| ISA | Instruction Set Architecture |
| ABI | Application Binary Interface |
| IPC | Instructions Per Cycle |
| AoS | Array of Structures |
| SoA | Structure of Arrays |
| AoSoA | Array of Structures of Arrays |
| LTO | Link-Time Optimization |
| PGO | Profile-Guided Optimization |
| NUMA | Non-Uniform Memory Access |
| SMT | Satisfiability Modulo Theories |
| H1 | Strict Foundation |
| H2 | Performance Engineered |
| H3 | Maximum Performance |
| V1 | Ordinary Verification |
| V2 | Performance-Critical Verification |
| V3 | Critical Verification |

# APPENDIX B: RECOMMENDED SOLVER REFERENCES

- Z3: https://github.com/Z3Prover/z3
- Bitwuzla: https://github.com/bitwuzla/bitwuzla
- cvc5: https://github.com/cvc5/cvc5
- Alive2: https://github.com/AliveToolkit/alive2
- STOKE: https://github.com/StanfordPL/stoke
- LLVM Machine Code Analyzer: https://llvm.org/docs/CommandGuide/llvm-mca.html

# APPENDIX C: REQUIRED IMPLEMENTATION CHECKLIST

## C implementation

- [ ] HPCS-OPT-C compliance.
- [ ] C23 mode documented.
- [ ] All prohibited features reviewed.
- [ ] Correct arithmetic and conversion semantics.
- [ ] Valid pointer and object lifetime.
- [ ] Alignment documented.
- [ ] Compiler output inspected.
- [ ] GCC and Clang comparisons completed.
- [ ] Reference implementation retained.

## x86-64 assembly

- [ ] HPCS-ASM-X86-64 compliance.
- [ ] ISA baseline documented.
- [ ] ABI documented.
- [ ] Register constraints validated.
- [ ] Flags accounted for.
- [ ] Stack alignment verified.
- [ ] Unsupported instructions excluded.
- [ ] SIMD requirements checked.
- [ ] Disassembly inspected.
- [ ] Equivalence tested.
- [ ] Benchmarks completed.

## AArch64 assembly

- [ ] HPCS-ASM-AARCH64 compliance.
- [ ] ISA baseline documented.
- [ ] ABI documented.
- [ ] Register preservation verified.
- [ ] X18 policy respected.
- [ ] X16/X17 usage reviewed.
- [ ] Stack alignment verified.
- [ ] NZCV effects accounted for.
- [ ] Memory ordering validated.
- [ ] SIMD/SVE requirements checked.
- [ ] Disassembly inspected.
- [ ] Equivalence tested.
- [ ] Benchmarks completed.

## Solver-assisted optimization

- [ ] Reference semantics extracted.
- [ ] Candidate instruction grammar defined.
- [ ] ISA constraints encoded.
- [ ] Correct solver theories selected.
- [ ] Z3 candidate search performed where applicable.
- [ ] Bitwuzla independent verification performed where required.
- [ ] cvc5 cross-check completed where designated.
- [ ] Unknown results rejected as proof.
- [ ] Counterexamples retained.
- [ ] Actual hardware benchmarks completed.
- [ ] Winning implementation independently reviewed.

# APPENDIX D: COMPLETION CRITERIA

HPCS-STD-001 is the complete master standard.

A project adopting HPCS MUST declare its conformance level, compiler profile, architecture profile, and applicable verification requirements.

The standard includes:

- A complete foundational C and assembly engineering framework.
- A canonical C23 optimization profile.
- An x86-64 assembly engineering profile.
- An AArch64 assembly engineering profile.
- Explicit banned and restricted language features.
- Explicit instruction-family guidance.
- Architecture-specific optimization requirements.
- Compiler comparison requirements.
- Formal solver-assisted superoptimization.
- Independent verification requirements.
- Benchmarking and performance certification.

**End of HPCS-STD-001, Version 1.1.0.**
