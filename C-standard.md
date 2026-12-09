# HPCS-STD-001
# High-Performance C, Inline Assembly, and Machine-Level Engineering Standard

**Version:** 1.6.0  
**Status:** Normative Master Specification  
**Classification:** Maximum-Performance Systems Engineering  
**Primary Language:** ISO C23  
**Assembly Language:** GNU Extended Inline Assembly  
**Compiler Families:** GCC and Clang/LLVM  
**Target Architectures:** x86-64 and AArch64  
**Optimization Model:** C, Inline Assembly, and Joint Optimization  
**Solver Architecture:** Offline SMT-Assisted Source Optimization  
**Primary Solvers:** Z3, Bitwuzla, cvc5  
**Verification:** Formal, Differential, Property-Based, and Empirical  
**Conformance:** One Standard, No Tiers

---

# PART I. FOUNDATIONAL REQUIREMENTS

# 0. Authority, Scope, and Normative Terminology

## 0.1 Scope

HPCS defines a rigorous engineering standard for producing maximum-performance systems software using C23 and architecture-specific GNU extended inline assembly.

It governs:

- C23 language usage.
- C source architecture.
- C language feature restrictions.
- Prohibited programming practices.
- Type and arithmetic semantics.
- Pointer correctness.
- Object lifetime.
- Memory allocation.
- Data representation.
- Cache engineering.
- Compiler optimization.
- Compiler-generated machine code.
- GNU extended inline assembly.
- x86-64 assembly instructions.
- AArch64 assembly instructions.
- SIMD programming.
- Register allocation.
- Instruction scheduling.
- Memory-level parallelism.
- Multithreading.
- Formal verification.
- Solver-assisted optimization.
- Performance measurement.
- Security.
- Build reproducibility.

The central engineering objective is to maximize useful execution performance while preserving correctness and the declared system contract.

## 0.2 Normative terminology

| Term | Meaning |
|---|---|
| MUST | Absolute requirement |
| MUST NOT | Absolute prohibition |
| REQUIRED | Mandatory requirement |
| SHOULD | Strong recommendation; deviations require justification |
| SHOULD NOT | Strong discouragement; deviations require justification |
| MAY | Permitted behavior |
| PROHIBITED | Explicitly forbidden behavior |

## 0.3 One unified standard

HPCS has no conformance tiers.

There are no:

- H1, H2, or H3 levels.
- Basic or advanced compliance classes.
- Reduced verification classes.
- Optional correctness requirements.
- Reduced assembly obligations.
- Beginner implementation profiles.

Every project adopting HPCS MUST satisfy all requirements applicable to its implementation.

A requirement MAY be declared non-applicable only when the relevant behavior genuinely does not exist.

Non-applicability MUST be documented with a technical justification.

## 0.4 Requirement traceability

Normative requirements MUST have stable identifiers.

Code reviews, verification records, optimization records, and automated diagnostics SHOULD reference their applicable requirement identifiers.

## 0.5 General correctness requirement

No optimization is permitted to invalidate:

- Defined C behavior.
- Assembly semantics.
- ABI requirements.
- Memory safety.
- Concurrency correctness.
- Security contracts.
- Required numerical properties.

Performance MUST NOT be obtained by introducing undefined behavior.

---

# 1. Mission and Performance Philosophy

## 1.1 Primary objective

HPCS MUST maximize useful computational work completed per unit of time on the actual target processor.

The complete execution path MUST be considered:

1. Algorithm selection.
2. C representation.
3. Data representation.
4. Memory allocation.
5. Memory access.
6. C compiler optimization.
7. Assembly instruction selection.
8. Register allocation.
9. Instruction scheduling.
10. Instruction delivery.
11. Execution-resource utilization.
12. SIMD execution.
13. Memory hierarchy.
14. Parallel execution.
15. Synchronization.
16. Result production.

Optimization MUST NOT be restricted to individual expressions or isolated instructions.

## 1.2 Primary objectives

| Priority | Objective |
|---|---|
| P0 | Correctness and defined behavior |
| P1 | Maximum useful-work throughput |
| P2 | Minimum operation latency where required |
| P3 | Maximum practical execution-resource utilization |
| P4 | Minimum unnecessary memory traffic |
| P5 | Maximum practical instruction-level parallelism |
| P6 | Maximum practical memory-level parallelism |
| P7 | Maximum useful SIMD throughput |
| P8 | Minimum unnecessary synchronization |
| P9 | Sustained performance |
| P10 | Predictable performance |

The priorities MUST be interpreted according to the actual workload.

A latency-sensitive operation MUST NOT be optimized exclusively for batch throughput.

## 1.3 Useful-work principle

CPU utilization MUST NOT be treated as a substitute for useful execution.

An implementation that saturates every processor core while performing unnecessary operations is not optimized.

The objective MUST be to maximize completed useful work per unit of time.

## 1.4 Whole-program optimization

Performance-critical components MUST be evaluated in their surrounding execution context.

An apparently expensive function MUST NOT be optimized without considering:

- Its callers.
- Its callees.
- Its input representation.
- Its output representation.
- Its memory access pattern.
- Its call frequency.
- Its register handoff.
- Its synchronization behavior.

The complete workload determines whether a transformation is beneficial.

## 1.5 Complexity

Implementation complexity MAY be increased substantially to achieve meaningful performance improvements.

Complexity MUST have a technical justification.

Unnecessary complexity without demonstrated performance, correctness, or architectural benefit MUST be rejected.

---

# PART II. C23 LANGUAGE STANDARD

# 2. C23 Foundation

## 2.1 Language baseline

All portable application and library C code MUST conform to ISO C23.

The compiler MUST explicitly select the intended language version.

Compiler-specific extensions MUST be isolated and documented.

## 2.2 Compiler families

GCC and Clang/LLVM MUST be supported as independent compiler profiles.

Their behavior and generated machine code MUST NOT be assumed equivalent.

## 2.3 C source philosophy

C MUST express the intended computation clearly.

The source MUST expose legitimate:

- Type information.
- Object bounds.
- Alignment.
- Aliasing properties.
- Dependencies.
- Control-flow structure.
- Arithmetic requirements.

The source MUST NOT conceal optimization opportunities through unnecessary abstraction or ambiguous contracts.

## 2.4 Function declarations

Every function MUST have an explicit declaration.

Old-style K&R function definitions are prohibited.

Implicit function declarations are prohibited.

Non-prototype declarations are prohibited.

Functions accepting no arguments MUST explicitly use `(void)` in their declarations.

## 2.5 Headers

Every header MUST be independently includable.

Headers MUST have appropriate guards.

Headers MUST NOT introduce unexpected externally linked objects or duplicate definitions.

Public headers MUST document:

- Parameter types.
- Return values.
- Ownership.
- Lifetime.
- Error behavior.
- Memory effects.
- Concurrency.
- Alignment.
- Relevant platform requirements.

## 2.6 Source organization

Source files MUST be organized around coherent implementation units.

A source module MUST have a defined responsibility.

Unrelated subsystems MUST NOT be coupled through hidden global state.

## 2.7 Function contracts

Every externally visible function MUST have a documented semantic contract.

Performance-critical internal functions SHOULD have explicit preconditions, postconditions, and invariants.

Function contracts MUST accurately describe:

- Valid input ranges.
- Buffer capacities.
- Pointer ownership.
- Pointer lifetime.
- Alignment.
- Aliasing.
- Side effects.
- Synchronization.
- Error behavior.

## 2.8 Expression discipline

Expressions MUST NOT depend on unspecified evaluation order.

Multiple modifications of the same scalar object within an unsequenced expression are prohibited.

Expressions MUST NOT obscure conversions, pointer mutations, memory effects, or resource ownership.

Side-effecting operations SHOULD be separated into explicitly sequenced statements.

## 2.9 Source readability

Source code MUST remain auditable.

The standard does not require verbose code when a direct implementation is clearer and equally safe.

The standard DOES require that optimization assumptions and non-obvious behavior be reviewable.

---

# 3. Explicit C Type and Arithmetic Requirements

## 3.1 Fixed-width types

Fixed-width integer types MUST be used when a specific width is required.

`size_t` SHOULD be used for object sizes and indexing where appropriate.

`ptrdiff_t` SHOULD be used for valid pointer differences.

Plain `char` MUST NOT be used for numerical byte processing.

`unsigned char` or an appropriately available fixed-width unsigned type SHOULD be used instead.

## 3.2 Integer promotions

Every performance-critical arithmetic expression MUST be understood with respect to:

- Integer promotions.
- Usual arithmetic conversions.
- Signedness.
- Operand width.
- Result width.
- Overflow behavior.
- Shift behavior.

## 3.3 Signed arithmetic

Signed overflow MUST NOT be relied upon.

Where overflow is possible, the implementation MUST use:

- Checked arithmetic.
- A sufficiently wide intermediate representation.
- A mathematically proven range.
- An explicitly defined alternative.

Compiler flags that globally redefine the desired arithmetic model MUST NOT be used as substitutes for correct source semantics.

## 3.4 Unsigned arithmetic

Unsigned modular arithmetic MAY be used.

The intended modulus and wrapping behavior MUST be understood.

Unsigned types MUST NOT be used merely to conceal invalid negative values or underflow.

## 3.5 Narrowing conversions

Potentially lossy conversions MUST be explicit.

The implementation MUST prove representability or specify the desired truncation behavior.

## 3.6 Shift operations

Shift counts MUST be valid for the promoted operand width.

Bit manipulation SHOULD use unsigned values.

Negative signed values MUST NOT be shifted where the result would rely on undefined or implementation-dependent behavior.

## 3.7 Division

Division and remainder operations MUST be examined for:

- Division by zero.
- Signed minimum divided by negative one.
- Operand promotion.
- Integer width.
- Latency.
- Throughput.

Strength reduction, multiplication by reciprocals, and specialized arithmetic MAY replace division when the required semantics are preserved.

## 3.8 Multiplication

Multiplication MUST be evaluated for intermediate overflow.

Where multiplication is used for array sizes or allocation calculations, overflow MUST be checked before allocation.

## 3.9 Enumerations

Enums SHOULD be used for logical enumerations.

They MUST NOT be relied upon as portable serialized representations.

Binary interfaces MUST explicitly specify integer representations.

## 3.10 Bit-precise integers

C23 `_BitInt` MAY be used where it provides a useful exact-width arithmetic representation.

Its ABI, code generation, conversion behavior, and performance MUST be evaluated.

---

# PART III. PROHIBITED C LANGUAGE FEATURES

# 4. Exhaustive C Feature Prohibition Register

The following features are prohibited in HPCS production C unless an explicit narrow exception is stated.

These restrictions are normative.

## 4.1 Variable-length arrays

**PROHIBITED.**

This includes:

- Local variable-length arrays.
- Nested variable-length arrays.
- Function parameter declarations relying on variable array bounds.
- Variable-sized stack buffers.
- Macro-generated variable-length arrays.

Use fixed-capacity arrays, explicit buffers, or approved memory allocation.

## 4.2 Dynamic stack allocation

`alloca` and equivalent compiler extensions are prohibited.

All stack usage MUST be bounded and analyzable.

## 4.3 `register`

The `register` storage-class specifier is prohibited.

It MUST NOT be used to request physical register allocation.

## 4.4 C23 `auto` type inference

C23 `auto` type inference is prohibited.

All variable declarations MUST specify their intended type explicitly.

The compiler and reviewers MUST be able to inspect width, signedness, and representation without reconstructing inference.

## 4.5 `typeof` and `typeof_unqual`

These are prohibited in handwritten application and library source.

Compiler-generated internal support code MAY use them when required by a documented implementation mechanism.

## 4.6 `_Generic`

`_Generic` is prohibited in the application and computational core.

Explicit typed functions MUST be preferred.

A compatibility interface MAY receive a narrowly documented exception if it introduces no hidden evaluation or conversion behavior.

## 4.7 Bitfields

C bitfields are prohibited.

This includes:

- Signed bitfields.
- Unsigned bitfields.
- Anonymous bitfields used for padding.
- Hardware-register bitfields.
- Network-format bitfields.
- File-format bitfields.
- Synchronization bitfields.

Use explicitly sized integers and masks.

## 4.8 Flexible array members

Flexible array members are prohibited.

Use explicit buffers, separate allocations, or fixed-capacity arrays.

## 4.9 Zero-length array extensions

Zero-length arrays and trailing-array allocation extensions are prohibited.

## 4.10 Anonymous structures and unions

Anonymous structures and unions are prohibited.

All nested representations MUST have named types and clear ownership.

## 4.11 Unrestricted union type punning

Union type punning is prohibited.

Tagged unions MAY be used where the active member is tracked and correct language semantics are maintained.

## 4.12 Packed structure extensions

Packed structure attributes are prohibited in ordinary data structures.

Packed layouts MAY be used inside isolated binary-format adapters where an external format requires them.

Every access MUST be handled safely with respect to alignment.

Portable internal interfaces MUST NOT expose a packed object as though it were naturally aligned.

## 4.13 Computed goto

GNU computed goto and labels-as-values are prohibited.

## 4.14 Nested functions

GNU nested functions are prohibited.

## 4.15 Statement expressions

GNU statement expressions are prohibited in ordinary C source.

## 4.16 Old-style C

Old-style function definitions, implicit declarations, and non-prototype declarations are prohibited.

## 4.17 Recursion

Direct and indirect recursion are prohibited.

This includes:

- Direct self-recursion.
- Mutual recursion.
- Recursive callbacks.
- Recursion hidden behind function pointers.
- Recursive parser calls.
- Recursive work-dispatch structures.

Algorithms MUST use explicit stacks, queues, worklists, state machines, or iterative control flow.

The prohibition exists to establish explicit execution depth and predictable stack consumption.

## 4.18 Nonlocal jumps

The following are prohibited:

- `setjmp`.
- `longjmp`.
- `sigsetjmp`.
- `siglongjmp`.

Normal error propagation and resource management MUST be used.

## 4.19 `goto`

C `goto` statements are prohibited.

Control flow MUST use structured loops, conditionals, and helper functions.

Resource cleanup MUST use explicit cleanup routines and ownership discipline.

## 4.20 GNU control-flow extensions

`asm goto`, computed goto, and equivalent hidden-control-flow extensions are prohibited in the standard portable implementation.

## 4.21 Mutable function-local statics

Mutable static local variables are prohibited.

Persistent state MUST be owned by an explicit module or object.

## 4.22 Mutable global variables

Public writable global variables are prohibited.

Internal mutable module state MUST have one explicitly declared owner and synchronization policy.

## 4.23 Variadic computational interfaces

Variadic functions are prohibited in the computational core.

A dedicated formatting adapter MAY use existing variadic interfaces outside performance-critical execution.

## 4.24 Function-pointer reinterpretation

The following are prohibited:

- Object-pointer to function-pointer conversions.
- Function-pointer to object-pointer conversions.
- Integer reconstruction of function pointers.
- Calling functions through incompatible function-pointer types.

## 4.25 Type-punning pointer casts

Arbitrary incompatible-pointer casts are prohibited.

Character-type access and correctly specified `memcpy` operations remain permitted.

## 4.26 Pointer-to-integer reconstruction

Arbitrary integer-to-pointer reconstruction is prohibited.

Platform-specific hardware interfaces MAY use documented conversions.

## 4.27 False alignment declarations

False alignment assertions are prohibited.

Compiler builtins and attributes MUST NOT claim alignment that the actual object does not possess.

## 4.28 False non-null declarations

False non-null assumptions are prohibited.

## 4.29 False aliasing declarations

False `restrict`, aliasing attributes, or compiler assumptions are prohibited.

## 4.30 False unreachable declarations

`__builtin_unreachable` MUST NOT be used to silence a compiler or conceal an unhandled case.

Every unreachable assertion MUST follow from a proven invariant.

## 4.31 False optimization assumptions

The following are prohibited when their conditions cannot be established:

- `__builtin_assume`.
- `__builtin_assume_aligned`.
- `__builtin_unreachable`.
- `__builtin_object_size` assumptions used without a valid object contract.
- Vectorization promises.
- Loop-independence declarations.
- False branch-probability annotations.

## 4.32 Floating-point environment manipulation

Dynamic rounding-mode changes MUST be isolated to numerical modules with an explicit contract.

Hidden floating-point environment modifications inside ordinary functions are prohibited.

## 4.33 Unbounded resource declarations

Unbounded stack arrays, unbounded recursion, and uncontrolled allocation based on input data are prohibited.

---

# PART IV. PROHIBITED C PROGRAMMING PRACTICES

# 5. Arithmetic and Conversion Violations

The following practices are prohibited throughout the project:

1. Silencing conversion warnings with arbitrary casts.
2. Assuming an integer type has a particular width without verification.
3. Mixing signed and unsigned values without understanding conversions.
4. Using signed overflow as wrapping arithmetic.
5. Using unsigned underflow to hide invalid input.
6. Multiplying allocation dimensions without overflow checks.
7. Shifting using an unvalidated count.
8. Narrowing pointers or indices without a range argument.
9. Using floating-point values as integer indices without explicit validation.
10. Using inaccurate approximate arithmetic without an error contract.
11. Assuming division cannot trap.
12. Assuming a numerical operation has identical results under every compiler optimization profile.

Every performance-critical calculation MUST have understood input ranges and intermediate ranges.

# 6. Pointer and Lifetime Violations

The following practices are prohibited:

- Returning pointers to expired automatic objects.
- Dereferencing one-past pointers.
- Using invalid pointer arithmetic.
- Retaining pointers after reallocation invalidates them.
- Accessing objects after their lifetime ends.
- Reading uninitialized storage.
- Passing incompatible pointer types to typed interfaces.
- Casting away `const` and modifying an actually const object.
- Casting away alignment requirements.
- Assuming pointer identity is preserved through arbitrary integer conversions.
- Keeping undocumented references into another subsystem's storage.
- Retaining pointers into temporary compound-literal storage beyond its lifetime.
- Exposing internal mutable buffers without an ownership contract.
- Sharing writable memory without synchronization.

Every pointer-bearing function MUST have an explicit ownership and lifetime contract.

# 7. Memory Management Violations

The following are prohibited:

- Ignoring allocation failure.
- Unchecked allocation-size multiplication.
- Reallocation while untracked aliases remain.
- Double-free.
- Freeing memory owned by another component.
- Returning memory that has already been released.
- Hidden allocation inside a hot kernel.
- Unbounded allocation based on untrusted input.
- Misaligned allocation for an over-aligned object.
- Uncontrolled memory fragmentation.
- Storing pointers into memory that can move without updating every dependent reference.
- Using zero-size allocation as a normal capacity mechanism.
- Assuming allocation succeeds.
- Assuming every all-bits-zero representation is a valid typed zero value.
- Using ordinary `memset` as guaranteed secret erasure.

The memory subsystem MUST enforce ownership, capacity, alignment, and release rules.

# 8. Initialization and Object Representation Violations

The following practices are prohibited:

- Reading padding bytes as application data.
- Comparing structures with `memcmp` when padding can differ.
- Assuming all-zero bytes initialize all pointer types portably.
- Assuming all-zero bytes represent every floating-point zero.
- Treating an arbitrary byte buffer as a fully initialized object of an unrelated type.
- Reusing expired objects through invalid type access.
- Reading inactive union representations without an applicable language guarantee.
- Serializing structures through raw object memory without an explicitly defined format.

## 8.1 Initialization policy

Typed initialization MUST be used where representation guarantees are necessary.

`memset` MAY be used for byte buffers and objects whose all-zero representation is explicitly valid for the intended operation.

# 9. Control-Flow Violations

The following are prohibited:

- Recursive execution.
- Unstructured goto.
- Nonlocal jumps.
- Hidden control flow inside macros.
- Unsequenced side effects.
- Uncontrolled switch fallthrough.
- Unreachable-code assertions without proof.
- Infinite loops without a documented termination or progress contract.
- Loops depending on signed overflow.
- Hidden blocking calls in computational kernels.
- Implicit state machines implemented through mutable globals.

Every loop MUST have an understandable termination or progress condition.

Every switch branch MUST explicitly terminate or use an explicitly approved fallthrough mechanism.

# 10. Loop and Algorithm Violations

The following are prohibited in hot kernels unless a documented measurement establishes a specific exception:

- Recomputing loop invariants.
- Repeatedly calculating constant bounds.
- Repeated division when a valid cheaper transformation exists.
- Redundant address calculations.
- Repeated copying of large structures.
- Unnecessary pointer chasing.
- Unnecessary function-pointer dispatch.
- Unnecessary allocation.
- Unbounded callback invocation.
- Excessive loop unrolling.
- Excessive register pressure.
- Artificial dependency chains.
- Unnecessary serialization.
- Unvalidated prefetch distances.
- Uncontrolled data-dependent table lookups.
- Generic processing of a simple specialized case where a more efficient equivalent implementation exists.

# 11. Concurrency Violations

The following are prohibited:

- Data races.
- Volatile-based synchronization.
- Missing atomic ordering.
- Unnecessary sequentially consistent atomics.
- Unbounded spinning.
- Spinlocks without a progress analysis.
- Lock-order cycles without prevention.
- Uncontrolled shared scratch storage.
- False sharing left uninvestigated.
- Thread creation inside computational inner loops.
- Unbounded work queues.
- Unnecessary cross-core ownership transfers.
- Lock-free claims unsupported by actual progress analysis.
- Atomic operations used without understanding their lock-free properties.

# 12. Compiler-Assumption Violations

The following are prohibited:

- Disabling strict aliasing to accommodate incorrect source.
- Enabling global fast-math to hide numerical errors.
- Disabling warnings to avoid fixing defects.
- Adding false alignment assumptions.
- Adding false non-null assumptions.
- Adding false `restrict` contracts.
- Adding false unreachable paths.
- Using compiler intrinsics without validating their target requirements.
- Relying on incidental compiler register assignments.
- Relying on accidental instruction placement.
- Using undefined behavior as a compiler optimization hint.

# 13. API Design Violations

The following are prohibited:

- Unclear buffer capacity.
- Unclear ownership.
- Unclear lifetime.
- Undocumented aliasing.
- Undocumented alignment.
- Untyped error conventions.
- Hidden global state.
- Silent mutation.
- Exposing mutable internal storage unnecessarily.
- Requiring unnecessary structure copies.
- Callback dispatch in an inner loop without a technical justification.
- APIs whose behavior depends on undocumented initialization order.

---

# PART V. STANDARD LIBRARY PROHIBITIONS

# 14. Prohibited String and Formatting Functions

The following MUST NOT be used in HPCS application source:

| Function | Reason |
|---|---|
| `gets` | No capacity control |
| `strcpy` | No destination capacity parameter |
| `strcat` | No destination capacity parameter |
| `sprintf` | No destination capacity parameter |
| `vsprintf` | No destination capacity parameter |
| `strncpy` | Truncation and termination behavior is unsuitable as a general safe interface |
| `strncat` | Truncation and termination behavior is unsuitable as a general safe interface |

Their use is prohibited even when a particular caller believes the destination is large enough.

Use explicit bounded operations or project-defined validated interfaces.

# 15. Prohibited Conversion and Parsing Functions

The following are prohibited for parsing untrusted or structured input:

- `atoi`.
- `atol`.
- `atoll`.
- `atof`.

Use checked parsing interfaces with:

- Explicit input length.
- Syntax validation.
- Range validation.
- Overflow detection.
- Defined failure behavior.

# 16. Prohibited Hidden-State Parsing

`strtok` is prohibited.

Parsing MUST use explicit state.

Parser state MUST be owned by the caller or parser object.

# 17. Formatted I/O Restrictions

General formatted I/O is prohibited inside computational kernels.

The following MUST NOT occur in hot paths:

- `printf`.
- `fprintf`.
- `sprintf`.
- `snprintf`.
- `vprintf`.
- `vsprintf`.
- `vsnprintf`.
- `scanf`.
- `fscanf`.
- General-purpose formatted scanning.

A dedicated diagnostic adapter MAY use safe formatting outside computational kernels.

# 18. Other Standard Library Restrictions

## 18.1 Random number generation

`rand` MUST NOT be used in computational or concurrent random-number generation.

Use an explicitly specified generator.

## 18.2 Sorting

`qsort` MUST NOT be used inside performance-critical kernels.

A specialized implementation SHOULD be used where comparator indirection or data layout affects performance.

## 18.3 Searching

`bsearch` MUST NOT be used inside designated hot kernels without an explicit comparison against a suitable specialized implementation.

## 18.4 Memory allocation

Direct calls to `malloc`, `calloc`, `realloc`, and `free` MUST be isolated to the designated memory-management subsystem.

Other components MUST use the approved memory interface.

## 18.5 Error state

`errno` MUST NOT be used as a hidden communication channel inside computational kernels.

Errors SHOULD be returned explicitly.

## 18.6 Locale

Locale-dependent parsing and formatting MUST NOT occur in computational kernels.

# 19. Approved Standard Library Usage

The standard library MAY be used where its semantics and performance are appropriate.

Particular care is REQUIRED for:

- `memcpy`.
- `memmove`.
- `memset`.
- `memcmp`.
- `strlen`.
- `strcmp`.
- `memchr`.
- Standard atomic operations.
- Character classification.
- Floating-point operations.
- Mathematical library functions.

Every library call appearing in a hot path MUST be inspected for its actual implementation, memory effects, call overhead, allocation behavior, and synchronization.

A library call MUST NOT automatically be replaced by hand-written code merely because it appears simpler.

---

# PART VI. C AND INLINE ASSEMBLY INTEGRATION

# 20. Inline Assembly Policy

## 20.1 Primary assembly form

GNU extended inline assembly is the primary assembly mechanism within HPCS C source.

The preferred interface is:

`__asm__ volatile (...)`

where `volatile` is used only when the actual side-effect contract requires it.

## 20.2 Assembly as a first-class implementation choice

Inline assembly MAY implement:

- Arithmetic.
- Bit manipulation.
- Register-sensitive sequences.
- Atomic operations.
- Specialized SIMD operations.
- Architecture-specific memory operations.
- Instruction sequences not adequately exposed through intrinsics.

## 20.3 No arbitrary assembly percentage

There is no limit on how much inline assembly a component may contain.

However, every assembly block MUST have a documented purpose.

## 20.4 GNU extended assembly constraints

Every block MUST accurately describe:

- Inputs.
- Outputs.
- Read/write operands.
- Tied operands.
- Early-clobber outputs.
- Register constraints.
- Immediate constraints.
- Memory constraints.
- Register clobbers.
- Condition-code effects.
- Memory effects.
- Control-flow effects.

## 20.5 Operand naming

Symbolic operand names SHOULD be used in nontrivial assembly blocks.

This improves reviewability and reduces accidental operand-index mistakes.

## 20.6 Input-only operands

An input-only operand MUST NOT be modified by the assembly.

Modified operands MUST be declared as outputs or read/write operands.

## 20.7 Register clobbers

Every modified register not otherwise represented as an output MUST be declared correctly.

## 20.8 Early-clobber

Early-clobber MUST be used where an output can be written before the relevant inputs have been consumed.

## 20.9 Condition codes

Every relevant condition-code modification MUST be described.

On x86-64, RFLAGS behavior MUST be modeled correctly.

On AArch64, NZCV behavior MUST be modeled correctly.

## 20.10 Memory operands

Precise memory operands SHOULD be used whenever possible.

The `"memory"` clobber MUST be included whenever the block performs otherwise unrepresented memory effects that the compiler must account for.

Unnecessary blanket memory clobbers SHOULD be eliminated.

## 20.11 Compiler barrier distinction

A compiler memory barrier does not establish processor-level synchronization.

A hardware fence does not automatically establish C memory-model synchronization.

The appropriate mechanism MUST be selected for the actual requirement.

## 20.12 Stack pointer

Ordinary extended inline assembly MUST NOT leave the stack pointer modified.

Untracked push/pop operations, stack-frame changes, and hidden stack allocation are prohibited in ordinary inline assembly.

## 20.13 Calls

Hidden function calls inside ordinary inline assembly are prohibited.

## 20.14 Hidden control flow

Control flow leaving an assembly block without an accurately represented compiler contract is prohibited.

## 20.15 Basic assembly

GNU basic inline assembly SHOULD NOT be used inside ordinary functions.

It MAY be used in explicitly controlled file-scope or platform-specific contexts.

## 20.16 Assembly correctness

Every nontrivial block MUST be checked for:

- Correct operands.
- Correct constraints.
- Correct clobbers.
- Correct flag behavior.
- Correct memory effects.
- Correct stack behavior.
- Supported ISA.
- Compiler compatibility.
- Semantic equivalence.

---

# PART VII. ARCHITECTURE-SPECIFIC ASSEMBLY

# 21. x86-64 Assembly Profile

## 21.1 Target declaration

Every x86-64 implementation MUST identify:

- ABI.
- ISA baseline.
- Optional extensions.
- CPU feature requirements.
- Compiler profile.
- Operating-system support.

## 21.2 General-purpose registers

- RAX.
- RBX.
- RCX.
- RDX.
- RSI.
- RDI.
- RBP.
- RSP.
- R8-R15.

Architectural state:

- RIP.
- RFLAGS.

Vector state:

- XMM.
- YMM.
- ZMM where supported.
- K-mask registers where supported.

## 21.3 Mandatory instruction families to investigate

| Category | Instructions |
|---|---|
| Data movement | MOV, MOVZX, MOVSX, MOVSXD |
| Arithmetic | ADD, SUB, ADC, SBB, MUL, IMUL |
| Address arithmetic | LEA |
| Logic | AND, OR, XOR, NOT |
| Shifts and rotations | SHL, SHR, SAR, ROL, ROR, SHRD, SHLD |
| Compare | CMP, TEST |
| Conditional | CMOVcc, SETcc |
| Bit extraction | BEXTR, BZHI |
| Bit deposition | PDEP, PEXT |
| Bit manipulation | BLSI, BLSMSK, BLSR |
| Bit counting | POPCNT, LZCNT, TZCNT |
| Advanced arithmetic | MULX, ADCX, ADOX |
| SIMD | SSE, AVX, AVX2, AVX-512 |
| Fused arithmetic | FMA |
| Vector neural/integer | Relevant VNNI extensions |
| Vector crypto | AES-NI, VAES, PCLMULQDQ, GFNI |
| Atomic | LOCK-prefixed operations and applicable extensions |
| Memory | Ordinary, streaming, masked, gather, scatter operations |
| Prefetch | PREFETCH variants |
| Matrix operations | AMX where supported |

The compiler MUST maintain an accurate ISA instruction inventory.

## 21.4 Required instruction investigations

The optimizer MUST investigate applicable alternatives for:

1. Address calculation.
2. Multiplication.
3. Division.
4. Bit extraction.
5. Bit insertion.
6. Carry-chain arithmetic.
7. Conditional execution.
8. Branch elimination.
9. Vector arithmetic.
10. Memory access.
11. Atomic access.
12. Prefetching.
13. Fused operations.

## 21.5 Prohibited instructions

The following are prohibited in ordinary user-mode HPCS application code:

- CLI.
- STI.
- HLT.
- Unauthorized privileged instructions.
- Unauthorized port I/O.
- Unauthorized control-register access.
- Unauthorized model-specific register access.
- Unsupported instruction encodings.

## 21.6 Restricted instructions

| Instruction family | Restriction |
|---|---|
| x87 | Prohibited in new general-purpose floating-point kernels |
| MMX | Prohibited in new general-purpose SIMD code |
| LOOP | Requires specific benchmark evidence |
| CPUID | Restricted to feature detection and system interfaces |
| RDTSC/RDTSCP | Restricted to correctly ordered measurement |
| PAUSE | Restricted to justified spin-waiting |
| SYSCALL | Restricted to controlled OS interfaces |
| LOCK | Requires an atomic-operation contract |
| LFENCE/MFENCE/SFENCE | Requires ordering or security justification |
| AVX-512 | Requires feature, OS-state, and frequency validation |
| TSX | Requires explicit transactional analysis |
| AMX | Requires OS and architectural-state validation |

Legal instructions MUST NOT be excluded based merely on reputation.

## 21.7 ABI requirements

System V AMD64 and Microsoft x64 MUST be implemented as independent ABI profiles.

The compiler MUST account for:

- Argument registers.
- Return registers.
- Preserved registers.
- Caller-saved registers.
- Shadow space.
- Stack alignment.
- Red-zone availability.
- Vector state.
- Variadic behavior.
- Unwind information.

## 21.8 Register engineering

The optimizer MUST account for:

- Partial-register effects.
- Register aliases.
- Vector-register pressure.
- Mask-register pressure.
- Register spilling.
- Reloading.
- Caller/callee preservation.
- Fixed-register instruction requirements.

## 21.9 SIMD

AVX2 and AVX-512 MUST be investigated where relevant and supported.

The wider vector implementation MUST NOT automatically be accepted.

Frequency behavior, dependency depth, vector-register demand, memory bandwidth, code size, and tail overhead MUST be evaluated.

## 21.10 Memory

The optimizer MUST investigate:

- Load/store addressing.
- Alignment.
- Store forwarding.
- Address-generation resources.
- Streaming operations.
- Prefetch distance.
- Cache-line behavior.
- Memory-level parallelism.

---

# 22. AArch64 Assembly Profile

## 22.1 Target declaration

Every AArch64 implementation MUST declare:

- Architecture version.
- Optional extensions.
- ABI.
- Operating system.
- Compiler profile.
- Object format.

## 22.2 General-purpose registers

- X0-X30.
- W0-W30.
- SP.
- XZR/WZR.
- NZCV.

Vector and predicate state:

- V0-V31.
- Z0-Z31 where supported.
- P0-P15 where supported.
- Applicable SME state.

## 22.3 Register restrictions

X18 MUST respect platform-specific reservation.

X16 and X17 MUST be treated according to applicable intra-procedure-call conventions.

X29 and X30 MUST comply with frame and return conventions.

SP MUST maintain required alignment.

## 22.4 Mandatory instruction families to investigate

| Category | Instructions |
|---|---|
| Arithmetic | ADD, SUB, ADDS, SUBS, ADC, SBC |
| Multiplication | MUL, MADD, MSUB, SMULL, UMULL |
| Division | SDIV, UDIV |
| Logic | AND, ORR, EOR, BIC, ORN |
| Bitfield | UBFM, SBFM, BFM, EXTR |
| Conditional | CSEL, CSINC, CSINV, CSNEG |
| Comparison | CMP, CMN, TST |
| Branching | B, BL, BR, BLR, RET, B.cond, CBZ, CBNZ, TBZ, TBNZ |
| Memory | LDR, STR, LDP, STP, LDUR, STUR |
| Atomics | LDAR, STLR, LDAXR, STLXR, CAS and applicable LSE operations |
| SIMD | NEON |
| Scalable SIMD | SVE, SVE2 |
| Matrix execution | SME, SME2 |
| Floating point | FADD, FSUB, FMUL, FDIV, FMLA |
| Specialized arithmetic | Dot-product, I8MM, BF16 |
| Cryptography | AES, SHA, PMULL, SM4 and available extensions |
| Prefetch | PRFM |
| Barriers | DMB, DSB, ISB where required |

## 22.5 Prohibited operations

Unauthorized privileged instructions and unauthorized system-register access are prohibited.

Unsupported ISA extensions MUST NOT be executed.

## 22.6 Restricted operations

The following require a documented architectural purpose:

- DMB.
- DSB.
- ISB.
- Exclusive-access loops.
- Cache-maintenance instructions.
- System-register accesses.
- Special execution-mode transitions.

## 22.7 Register engineering

The optimizer MUST model:

- General-purpose register aliases.
- W/X relationships.
- Vector register widths.
- Predicate registers.
- Special register restrictions.
- ABI preservation.
- Register spilling.

## 22.8 Arithmetic

The optimizer MUST investigate:

- Shifted operands.
- Extended operands.
- Multiply-accumulate.
- Carry-chain operations.
- Bitfield operations.
- Combined addressing.
- Conditional selection.

## 22.9 NEON

NEON MUST be investigated for suitable data-parallel kernels.

## 22.10 SVE and SVE2

SVE and SVE2 MUST be investigated where the target provides them.

Vector-length-agnostic implementations SHOULD be preferred when appropriate.

## 22.11 SME and SME2

Matrix-intensive workloads SHOULD investigate SME and SME2 when available.

The compiler MUST account for architectural state, execution mode, feature availability, and ABI constraints.

## 22.12 Atomics

LSE and exclusive-access implementations SHOULD be compared.

Correct C synchronization semantics MUST be preserved.

## 22.13 Memory

The optimizer MUST investigate:

- Pair loads and stores.
- Address-generation forms.
- Cache behavior.
- TLB pressure.
- Prefetching.
- Memory-level parallelism.
- NUMA placement.

## 22.14 ABI

The applicable AArch64 platform ABI MUST be followed exactly.

---

# PART VIII. JOINT C AND INLINE ASSEMBLY OPTIMIZATION

# 23. Unified Optimization Domain

## 23.1 Fundamental requirement

C and inline assembly MUST be treated as two parts of the same computation.

They MUST NOT be optimized independently when the surrounding computation materially affects the generated code or semantic contract.

## 23.2 Three optimization domains

HPCS defines:

**Domain A: C optimization**

Optimizes typed C code, expressions, dataflow, control flow, memory behavior, loops, and algorithms.

**Domain B: Inline assembly optimization**

Optimizes GNU extended assembly blocks and their machine instructions, operands, constraints, and clobbers.

**Domain C: Joint C/assembly optimization**

Optimizes the combined computation across C and inline assembly boundaries.

All three domains are mandatory parts of the HPCS optimization architecture.

## 23.3 C optimization scope

The C optimizer MUST investigate:

- Arithmetic transformations.
- Constant propagation.
- Strength reduction.
- Loop transformations.
- Redundant computation.
- Memory reuse.
- Load elimination.
- Store elimination.
- Inlining.
- Function specialization.
- Control-flow simplification.
- Data representation.
- SIMD conversion.
- Algorithmic alternatives.

## 23.4 Assembly optimization scope

The assembly optimizer MUST investigate:

- Instruction substitution.
- Instruction combination.
- Register assignments.
- Operand constraints.
- Early-clobber requirements.
- Flag dependencies.
- Memory effects.
- Scheduling.
- Dependency depth.
- Vector instructions.
- Architecture-specific alternatives.

## 23.5 Joint optimization scope

The joint optimizer MUST investigate:

- C/assembly operand conversions.
- Redundant register moves.
- Register handoffs.
- Repeated address calculations.
- Redundant memory accesses.
- Inlining around assembly.
- Unnecessary loads and stores.
- C-side arithmetic that could be absorbed into an assembly sequence.
- Assembly computation that should remain in C.
- Function-boundary overhead.
- Register-preservation overhead.
- Entire-kernel specialization.

## 23.6 No artificial language boundary

A valid optimization MUST NOT be rejected merely because it moves computation from C into inline assembly or from inline assembly back into C.

The transformation MUST preserve the complete semantics and compiler contract.

## 23.7 Joint semantic contract

The optimizer MUST account for:

- C observable behavior.
- Inline assembly operands.
- Assembly output values.
- Clobbered registers.
- Flags.
- Memory effects.
- Compiler assumptions.
- ABI requirements.

The output MUST preserve the complete combined behavior.

---

# PART IX. OFFLINE OPTIMIZATION WORKBENCH

# 24. Solver Execution Architecture

## 24.1 Fundamental decision

HPCS MUST NOT execute SMT solvers during ordinary compilation.

HPCS MUST NOT execute SMT solvers during application runtime.

HPCS MUST NOT execute SMT solvers as C constant-expression evaluation.

The solvers operate through a separate offline optimization workbench.

## 24.2 Optimization target

The workbench MUST optimize both:

1. C source code.
2. GNU extended inline assembly embedded in C source code.

The initial mandatory optimization target MUST include the HPCS compiler's own C and inline assembly implementation.

The workbench MAY additionally operate on other HPCS-adopting C codebases.

## 24.3 Optimization output

Accepted transformations MUST be incorporated into maintained C source, maintained inline assembly, or reproducible generated source artifacts before the normal build.

The normal compiler MUST build the already-optimized source without invoking the SMT solvers.

## 24.4 Source preservation

The workbench MUST retain:

- Original source.
- Original assembly blocks.
- Original semantic contracts.
- Candidate modifications.
- Verification records.
- Benchmark results.
- Final accepted source.

All accepted changes MUST be reviewable.

## 24.5 Offline optimization stages

The offline optimization system MUST support:

1. Source discovery.
2. C parsing.
3. Compiler semantic analysis.
4. Inline assembly extraction.
5. Operand and constraint parsing.
6. Semantic modeling.
7. Candidate generation.
8. Solver verification.
9. Compiler comparison.
10. Hardware benchmarking.
11. Source rewriting.
12. Regression testing.
13. Optimization record generation.

## 24.6 No compile-time solver invocation

The following are prohibited:

- Calling Z3 from a compiler constant-expression evaluator.
- Calling Bitwuzla from ordinary compilation.
- Calling cvc5 during normal application compilation.
- Spawning solvers during the HPCS compiler's ordinary build.
- Requiring SMT solvers to compile an HPCS application.
- Requiring SMT solvers to execute the compiled program.

The offline workbench MAY be built as a separate development tool.

---

# 25. C Source Optimization Workbench

## 25.1 Input representation

The C optimizer MUST analyze actual C source using a parser and semantic representation.

It SHOULD use compiler ASTs or a suitable typed intermediate representation.

Textual regular-expression rewriting MUST NOT be treated as a sufficient C optimizer.

## 25.2 Type preservation

Every transformation MUST account for:

- Integer widths.
- Signedness.
- Promotions.
- Overflow.
- Pointer semantics.
- Object lifetimes.
- Alias relationships.
- Alignment.
- Floating-point behavior.
- Concurrency.
- Observable side effects.

## 25.3 Candidate generation

The C optimizer SHOULD generate candidates involving:

- Constant folding.
- Constant propagation.
- Strength reduction.
- Algebraic transformations.
- Loop transformations.
- Common subexpression elimination.
- Dead-code elimination.
- Inlining.
- Specialization.
- Memory-layout alternatives.
- Dataflow optimization.
- SIMD opportunities.
- Alternative algorithms.

## 25.4 Algebraic transformations

Transformations MUST preserve C semantics.

For example, integer arithmetic with defined modular behavior MAY be transformed using appropriate bit-vector reasoning.

Signed overflow MUST NOT be assumed to wrap.

## 25.5 Pointer transformations

Pointer transformations MUST preserve object identity, provenance, alignment, lifetime, and aliasing assumptions.

A bit-vector proof of integer equality is insufficient to prove pointer transformation correctness.

## 25.6 Floating-point transformations

Floating-point transformations MUST respect the declared numerical contract.

Reassociation, contraction, reciprocal substitution, and approximation MUST NOT be performed silently.

## 25.7 C optimization validation

The workbench MUST:

1. Produce a candidate.
2. Check semantic validity.
3. Run applicable static analysis.
4. Compile with GCC.
5. Compile with Clang.
6. Run correctness tests.
7. Run differential tests where applicable.
8. Inspect generated machine code.
9. Benchmark the candidate.
10. Retain or reject the modification.

## 25.8 Solver limitations

SMT solvers MAY verify bounded and precisely modeled C transformations.

They MUST NOT be assumed capable of proving arbitrary source-level program equivalence, pointer safety, concurrency behavior, or termination from a simple bit-vector query.

The verification method MUST match the actual property.

---

# 26. Inline Assembly Optimization Workbench

## 26.1 Primary target

The assembly optimizer MUST operate on GNU extended inline assembly embedded within C source.

The optimizer MUST NOT assume that arbitrary assembly text can be safely rewritten without understanding its compiler-visible interface.

## 26.2 Extraction

Every inline assembly block MUST be extracted with its:

- Template.
- Inputs.
- Outputs.
- Read/write operands.
- Tied operands.
- Register constraints.
- Immediate constraints.
- Early-clobber constraints.
- Clobbers.
- Memory effects.
- Condition-code effects.
- Control-flow effects.
- Target architecture.
- Compiler dialect requirements.

## 26.3 Parsing

The optimizer MUST parse instructions into a structured representation.

Textual substitution alone is prohibited.

## 26.4 Semantic interpretation

Each supported instruction MUST have a correct semantic model.

The model MUST cover:

- Operand widths.
- Register effects.
- Flags.
- Memory.
- Control flow.
- Implicit operands.
- Architecture requirements.
- Observable exceptions.

## 26.5 Candidate generation

The assembly optimizer MUST generate alternatives involving:

- Instruction substitution.
- Instruction reordering.
- Arithmetic rewriting.
- Logical rewriting.
- Address-generation changes.
- Register assignment changes.
- Instruction fusion.
- Dependency reduction.
- Branch changes.
- SIMD changes.
- Memory-operation changes.

## 26.6 Constraint preservation

Every candidate MUST preserve the original extended-assembly contract.

If the candidate needs different compiler constraints, the workbench MUST generate and verify the corresponding updated constraints.

## 26.7 Assembly replacement

An optimized assembly block MUST NOT be written back into source until:

- Its instruction semantics are verified.
- Its constraints are valid.
- Its clobbers are correct.
- Its compiler compatibility is tested.
- Its surrounding C semantics are preserved.

## 26.8 Opaque blocks

Unrecognized assembly, unsupported instructions, or incomplete semantic models MUST be treated as opaque.

The workbench MUST NOT rewrite across opaque state effects.

---

# 27. Joint C and Assembly Optimization Workbench

## 27.1 Full computation

The joint optimizer MUST examine the C operations surrounding each nontrivial inline assembly block.

It MUST model the combined computation.

## 27.2 Boundary optimization

The optimizer MUST investigate:

- Value conversions.
- Register movement.
- Redundant intermediate values.
- Address computations.
- Memory transfers.
- Function calls.
- Reloads.
- Register-preservation overhead.

## 27.3 Cross-boundary transformations

A transformation MAY:

- Move a valid computation from C into inline assembly.
- Move a computation from inline assembly into C.
- Combine multiple assembly operations.
- Remove assembly that is no longer beneficial.
- Replace multiple C/assembly steps with one integrated operation.

Every transformation MUST preserve the combined semantic contract.

## 27.4 Global comparison

The optimized C/assembly combination MUST be benchmarked as a whole.

An assembly block that is individually faster MUST NOT be accepted if it makes the surrounding kernel slower.

## 27.5 Winning implementation

The winning implementation MUST be selected from verified full-kernel candidates.

---

# PART X. SOLVER ARCHITECTURE

# 28. Solver Selection

## 28.1 Z3

Z3 MUST be the primary SMT solver.

It SHOULD handle:

- Fixed-width bit-vectors.
- Arithmetic constraints.
- Instruction equivalence.
- Candidate synthesis constraints.
- Register-state constraints.
- Bounded optimization objectives.

## 28.2 Bitwuzla

Bitwuzla MUST be supported as an independent solver.

It SHOULD verify:

- Bit-vector transformations.
- Arithmetic sequences.
- Fixed-width instruction semantics.
- Relevant floating-point transformations.
- Array-state properties where appropriately modeled.

## 28.3 cvc5

cvc5 SHOULD be supported as an additional independent solver for verification and suitable theory combinations.

## 28.4 Solver execution

All solver execution MUST occur through the offline optimization workbench.

It MUST NOT occur in ordinary compilation or application execution.

## 28.5 Solver APIs

The workbench SHOULD use supported in-process solver APIs.

External command-line solver processes MAY be used for research or diagnostics, but MUST NOT be required for ordinary optimizer operation.

## 28.6 Candidate equivalence

For an original program fragment \(O\), a candidate \(C\), and modeled initial state \(S\), the optimizer SHOULD construct an inequivalence query:

\[
\exists S:\operatorname{Obs}(O,S)\ne\operatorname{Obs}(C,S)
\]

Where `Obs` contains the relevant observable result and machine state.

An unsatisfiable query establishes equivalence under the model.

A satisfiable query provides a counterexample.

## 28.7 Counterexample-guided synthesis

The workbench SHOULD implement Counterexample-Guided Inductive Synthesis where appropriate.

It SHOULD:

1. Generate a candidate.
2. Verify equivalence.
3. Capture counterexamples.
4. Refine candidate constraints.
5. Generate a new candidate.
6. Continue until an acceptable candidate is found or search ends.

## 28.8 Independent checking

Important transformations SHOULD be checked by an independent solver.

Solver disagreement MUST trigger investigation.

## 28.9 Unknown results

Timeout, `unknown`, crash, unsupported theory, incomplete model, and resource exhaustion MUST NOT count as successful verification.

## 28.10 Proof records

Every accepted transformation MUST record:

- Original source.
- Candidate source.
- Semantic model.
- Solver.
- Solver version.
- Query identity.
- Solver result.
- Assumptions.
- Limitations.
- Counterexamples if applicable.

---

# PART XI. SUPEROPTIMIZATION

# 29. HPCS Candidate Search Engine

## 29.1 Purpose

The workbench MUST provide an optimization-search mechanism around the SMT solvers.

An SMT solver alone is not a complete superoptimizer.

Candidate generation, target semantics, cost estimation, and benchmarking are separate required subsystems.

## 29.2 Search algorithms

The workbench SHOULD support:

- Bounded instruction enumeration.
- CEGIS.
- Stochastic search.
- Genetic search.
- Search-guided rewriting.
- Equality saturation where appropriate.
- Dynamic-programming-based instruction selection.
- Cost-guided candidate exploration.
- Register-aware search.

## 29.3 Search domains

The following domains MUST be supported or investigated:

1. Integer expressions.
2. Fixed-width arithmetic.
3. Bit manipulation.
4. Register-only instruction blocks.
5. Address generation.
6. Condition flags.
7. Inline assembly sequences.
8. SIMD sequences.
9. Memory operations.
10. Loop bodies.
11. Combined C/assembly kernels.

## 29.4 Optimization objectives

Candidate selection MUST consider:

- Correctness.
- Instruction latency.
- Reciprocal throughput.
- Dependency depth.
- Execution-resource pressure.
- Register pressure.
- Memory traffic.
- Branch behavior.
- Code size.

Correctness MUST be a hard constraint, not a weighted preference.

## 29.5 Pareto optimization

The search SHOULD retain nondominated candidates for relevant objectives.

A latency-oriented candidate MAY differ from the best throughput-oriented candidate.

Both MAY be retained where deployment workloads justify them.

## 29.6 Search completeness

The optimizer MUST distinguish between:

- Proven optimum within a bounded search space.
- Best candidate found.
- Heuristic improvement.
- Unproven candidate.

A bounded search result MUST NOT be described as globally optimal.

---

# PART XII. ARCHITECTURE-SPECIFIC COST MODELS

# 30. Hardware Cost Modeling

## 30.1 Separate models

x86-64 and AArch64 MUST have separate cost models.

## 30.2 Microarchitecture-specific models

Where processors differ materially, the workbench SHOULD maintain separate target models.

## 30.3 Required cost data

Models SHOULD include:

- Instruction latency.
- Reciprocal throughput.
- Execution-resource usage.
- Register constraints.
- Load/store costs.
- Memory addressing costs.
- Branch behavior.
- Vector operation costs.
- Code size.
- Relevant frequency effects.

## 30.4 Static scheduling

Static scheduling analysis MAY use llvm-mca or an equivalent target-aware model.

Static estimates MUST NOT be represented as measured hardware performance.

## 30.5 Model maintenance

Cost models MUST be versioned.

The processor and evidence associated with each model MUST be recorded.

## 30.6 Model accuracy

The workbench SHOULD compare predictions with physical measurements.

Large prediction errors MUST be investigated.

## 30.7 Final authority

Actual target hardware is the final performance authority.

---

# PART XIII. REGISTER ALLOCATION

# 31. Register Engineering

## 31.1 General requirement

All nontrivial optimized assembly MUST receive register-pressure analysis.

## 31.2 Allocation

The optimizer MUST account for:

- Live ranges.
- Register classes.
- Fixed-register instructions.
- Register aliases.
- Caller/callee preservation.
- Call-crossing values.
- Vector registers.
- Predicate registers.
- Spill costs.
- Rematerialization.

## 31.3 Algorithms

The workbench SHOULD implement and compare:

- Graph coloring.
- Iterated register coalescing.
- Linear scan.
- Live-range splitting.
- Priority allocation.
- Target-specific allocation heuristics.

## 31.4 Register coalescing

Unnecessary register copies SHOULD be eliminated.

Coalescing MUST NOT increase overall execution cost through excessive register pressure.

## 31.5 Spilling

Avoidable spills MUST be investigated.

The optimizer SHOULD consider:

- Rematerialization.
- Live-range splitting.
- Operation rescheduling.
- Register reuse.
- Reduced temporary lifetimes.

## 31.6 Physical register optimization

Physical-register constraints MUST be considered after the C and assembly candidates have been selected.

The final allocation MUST comply with the relevant ABI.

---

# PART XIV. INSTRUCTION SCHEDULING

# 32. Scheduling Requirements

## 32.1 Dependency graph

The optimizer MUST construct instruction dependency graphs for important assembly candidates.

The graph MUST account for:

- Data dependencies.
- Register anti-dependencies.
- Output dependencies.
- Memory dependencies.
- Flag dependencies.
- Control dependencies.

## 32.2 Instruction scheduling

The optimizer MUST evaluate instruction scheduling against target-specific instruction latency and throughput.

## 32.3 Independent operations

Independent operations SHOULD be exposed where this improves execution parallelism.

## 32.4 Multiple accumulators

Multiple independent accumulators SHOULD be evaluated for applicable arithmetic kernels.

## 32.5 Software pipelining

Suitable loops SHOULD be evaluated for software pipelining.

## 32.6 Register pressure

Scheduling MUST account for the increased live ranges that can result from reordering.

An instruction schedule MUST NOT be selected solely because it shortens a theoretical dependency chain.

## 32.7 Final instruction ordering

The selected instruction ordering MUST be correct for the target architecture's memory and execution semantics.

---

# PART XV. SIMD AND VECTOR ENGINEERING

# 33. Vector Optimization

## 33.1 Mandatory investigation

Every suitable data-parallel kernel MUST undergo vectorization investigation.

## 33.2 Required alternatives

Where applicable, the implementation MUST consider:

- C autovectorization.
- Explicit compiler intrinsics.
- Handwritten inline SIMD assembly.
- NEON.
- AVX2.
- AVX-512.
- SVE.
- SVE2.
- SME/SME2.

## 33.3 Vector width

Wider vector widths MUST NOT automatically be accepted.

The optimizer MUST consider:

- Frequency behavior.
- Register pressure.
- Memory bandwidth.
- Instruction throughput.
- Dependency depth.
- Tail overhead.
- Code footprint.

## 33.4 Tail handling

Tail handling MUST be optimized as part of the whole vectorized loop.

## 33.5 Predication

Mask and predicate operations SHOULD be used where appropriate.

## 33.6 Floating point

Vector floating-point transformations MUST preserve the numerical contract.

## 33.7 Vector-length agnosticism

SVE implementations SHOULD use scalable vector-length-agnostic techniques where practical.

---

# PART XVI. MEMORY ENGINEERING

# 34. Memory Requirements

## 34.1 Allocation

Dynamic allocation MUST be isolated to the approved memory subsystem.

Every allocation MUST have:

- An owner.
- A capacity.
- An alignment.
- A lifetime.
- A release policy.
- A failure policy.

## 34.2 Hot paths

Uncontrolled allocation inside steady-state computational kernels is prohibited.

## 34.3 Preallocation

Repeated workload allocations SHOULD be moved into initialization.

## 34.4 Alignment

Alignment MUST be guaranteed before being assumed.

## 34.5 Cache locality

Hot data MUST be organized around actual access behavior.

## 34.6 False sharing

Shared mutable structures MUST be examined for cache-line contention.

## 34.7 Prefetching

Software prefetching MUST be measured.

Blind prefetching is prohibited.

## 34.8 Streaming operations

Non-temporal memory operations MAY be used where appropriate.

Their reuse behavior and ordering requirements MUST be evaluated.

## 34.9 TLB behavior

Irregular access workloads MUST consider TLB pressure.

## 34.10 NUMA

Multi-socket or NUMA-sensitive implementations SHOULD allocate memory near consuming threads.

---

# PART XVII. MULTITHREADING

# 35. Concurrency Engineering

## 35.1 C memory model

Every concurrent C implementation MUST satisfy the C memory model.

Data races are prohibited.

## 35.2 Synchronization

Every synchronization operation MUST have a defined correctness purpose.

Unnecessary synchronization MUST be eliminated.

## 35.3 Atomics

Atomic memory ordering MUST be the weakest ordering proven sufficient.

## 35.4 Assembly atomics

Raw assembly atomics MUST have a valid language-level synchronization contract.

Hardware atomicity alone MUST NOT be treated as proof of a valid C concurrent algorithm.

## 35.5 Task scheduling

Parallel work MUST consider:

- Task granularity.
- Load balancing.
- Queue contention.
- Work stealing.
- Thread affinity.
- NUMA placement.
- Synchronization frequency.

## 35.6 Spinning

Unbounded spinning is prohibited.

Adaptive waiting SHOULD be considered.

## 35.7 Scaling

Parallel implementations MUST have measured scaling results across appropriate worker counts.

---

# PART XVIII. FLOATING-POINT ENGINEERING

# 36. Numerical Correctness

## 36.1 Default policy

The strict numerical contract MUST be the default.

## 36.2 Fast math

Fast-math MUST NOT be globally enabled.

Relaxed numerical transformations MUST be authorized by explicit error and behavior requirements.

## 36.3 FMA

FMA contraction MUST follow the numerical contract.

## 36.4 Reassociation

Floating-point reassociation MUST NOT be performed without explicit permission.

## 36.5 Denormals

Flush-to-zero and denormals-are-zero modes MUST be documented.

## 36.6 Reproducibility

Numerically sensitive components MUST specify whether they require bitwise reproducibility or bounded numerical error.

---

# PART XIX. SECURITY

# 37. Security Requirements

Performance MUST NOT justify:

- Memory corruption.
- Invalid control transfers.
- ABI violations.
- Data races.
- Unauthorized privilege operations.
- Uncontrolled information disclosure.
- Violation of required constant-time behavior.
- Invalid speculative-execution defenses.
- Disabling required control-flow protection.

Assembly MUST comply with applicable platform security mechanisms.

Constant-time routines MUST avoid secret-dependent branches and memory access patterns.

---

# PART XX. TESTING AND VERIFICATION

# 38. Universal Verification Requirements

There are no reduced verification categories.

Every component MUST have appropriate correctness tests.

Every C/assembly transformation MUST have a verification record.

## 38.1 Required testing

Projects MUST maintain:

- Unit testing.
- Boundary testing.
- Regression testing.
- Static analysis.
- Compiler diagnostics.
- Appropriate sanitizer testing.
- Differential testing where applicable.
- Property testing where appropriate.
- Fuzzing where appropriate.

## 38.2 Assembly verification

Every assembly block MUST be checked against:

- Its operand contract.
- Its constraints.
- Its clobbers.
- Its flags.
- Its memory effects.
- Its ABI.
- Its supported ISA.

## 38.3 Formal verification

Formal verification SHOULD be used for transformations with appropriate machine-semantic models.

The project MUST distinguish proven, tested, assumed, and unverified properties.

## 38.4 Counterexamples

Solver-generated counterexamples MUST be retained as regression tests where applicable.

## 38.5 Solver failure

A solver timeout or unknown result MUST NOT result in acceptance of the unverified candidate.

The original implementation MUST remain available.

---

# PART XXI. PERFORMANCE MEASUREMENT

# 39. Mandatory Benchmarking

## 39.1 Baselines

Every identified hot kernel MUST have benchmark records for its relevant C and assembly implementations.

## 39.2 Metrics

Relevant measurements include:

- Wall-clock time.
- Cycles.
- Retired instructions.
- IPC.
- Branch misses.
- Cache misses.
- Memory bandwidth.
- Operations per second.
- Bytes per second.
- Latency distributions.
- Code size.
- Register spilling.

## 39.3 Environment

Every significant benchmark MUST record:

- CPU model.
- CPU generation.
- ISA.
- Compiler version.
- Build flags.
- ABI.
- Operating system.
- Frequency behavior.
- Thermal state.
- NUMA configuration.
- Input distribution.
- Measurement duration.

## 39.4 Sustained workloads

Long-running workloads SHOULD be tested for at least 60 seconds after initialization, with repeated independent trials.

## 39.5 Peak versus sustained

Peak performance MUST NOT be presented as sustained throughput.

## 39.6 Static estimates

Static cost estimates MUST NOT be represented as measured speedups.

## 39.7 Measurement variation

Benchmark comparisons MUST account for measurement uncertainty.

A difference within measurement noise MUST NOT be described as a demonstrated improvement.

---

# PART XXII. BUILD AND RELEASE

# 40. Build Requirements

## 40.1 Build profiles

The project MUST maintain:

- Correctness build.
- Verification build.
- Release performance build.
- Architecture-specific build configurations.

## 40.2 Compiler flags

All flags MUST be documented.

Global changes that alter aliasing, overflow, floating-point, or concurrency assumptions MUST undergo semantic review.

## 40.3 Diagnostics

Mandatory warnings MUST NOT be silently suppressed.

The project SHOULD use:

`-Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Wshadow -Wstrict-prototypes -Wmissing-prototypes -Wold-style-definition -Wcast-align -Wcast-qual -Wformat=2 -Wundef -Wvla -Walloca -Warray-bounds -Wuninitialized -Wrestrict -Wreturn-type -Werror`

Equivalent Clang diagnostics MUST be enabled where available.

Additional compiler-specific diagnostics SHOULD be enabled where useful.

## 40.4 Warning suppression

Suppressions MUST be local, documented, and reviewed.

Blanket warning suppression is prohibited.

## 40.5 Reproducibility

Release builds SHOULD be reproducible.

The compiler version, flags, target configuration, and source revisions MUST be recorded.

## 40.6 Optimization records

All accepted offline transformations MUST have retained source changes, verification evidence, and benchmark records.

## 40.7 No solver requirement for ordinary builds

The standard build MUST NOT require Z3, Bitwuzla, or cvc5 to optimize ordinary application code.

The solvers belong to the offline optimization workbench.

---

# PART XXIII. FINAL ACCEPTANCE

# 41. Unified Requirements

Every project adopting HPCS MUST satisfy all applicable requirements in this document.

Every C component MUST comply with the C restrictions.

Every inline assembly block MUST satisfy its compiler contract.

Every identified performance-critical function MUST receive assembly investigation.

Every C implementation MUST be compared with appropriate compiler-generated alternatives.

Every hot C/assembly combination MUST receive joint optimization investigation.

Every accepted offline transformation MUST have its verification record.

Every architecture-specific candidate MUST satisfy its ISA and ABI.

Every performance claim MUST have appropriate benchmark evidence.

There are no reduced-compliance paths.

---

# APPENDIX A. OFFLINE OPTIMIZATION WORKBENCH

The mandatory logical architecture is:

1. C23 source discovery.
2. C parsing and semantic analysis.
3. C AST or typed IR extraction.
4. Inline assembly discovery.
5. GNU extended assembly parsing.
6. Operand and constraint extraction.
7. C semantic modeling.
8. Machine instruction modeling.
9. Candidate generation.
10. Solver-assisted verification.
11. Independent solver checking.
12. GCC compilation.
13. Clang compilation.
14. Generated-code inspection.
15. Actual hardware benchmarking.
16. Joint C/assembly comparison.
17. Source modification generation.
18. Regression testing.
19. Acceptance record generation.

The workbench operates offline.

Normal compilation uses the accepted source without executing SMT solvers.

# APPENDIX B. COMPILER COMPARISON MATRIX

Every important hot kernel SHOULD retain the following competitors:

| Candidate | Implementation |
|---|---|
| C-GCC-O2 | GCC optimized C |
| C-GCC-O3 | GCC aggressive C |
| C-Clang-O2 | Clang optimized C |
| C-Clang-O3 | Clang aggressive C |
| C-GCC-LTO | GCC with LTO |
| C-Clang-LTO | Clang with LTO |
| C-PGO | Representative profile-guided C |
| C-INTRINSIC | Compiler intrinsic implementation |
| ASM-X86 | x86-64 handwritten inline assembly |
| ASM-A64 | AArch64 handwritten inline assembly |
| JOINT | Optimized C and inline assembly |
| SMT-CANDIDATE | Offline solver-generated candidate |

Not every architecture candidate applies to every deployment target.

# APPENDIX C. REQUIRED C AUDIT

The automated C audit MUST detect:

- Variable-length arrays.
- `alloca`.
- `register`.
- C23 `auto` inference.
- `typeof`.
- `typeof_unqual`.
- `_Generic` outside approved interfaces.
- Bitfields.
- Flexible array members.
- Zero-length arrays.
- Computed goto.
- Nested functions.
- Statement expressions.
- Old-style declarations.
- Implicit function declarations.
- Recursion.
- `goto`.
- `setjmp`.
- `longjmp`.
- Prohibited string functions.
- Prohibited parsing functions.
- Uncontrolled casts.
- Invalid pointer conversions.
- Unjustified `volatile`.
- Unchecked allocation arithmetic.
- Unjustified compiler assumptions.
- False alignment assertions.
- Data races.
- Prohibited global mutable state.

The audit MUST examine preprocessed and generated code where macros or code generation could conceal violations.

# APPENDIX D. REQUIRED INLINE ASSEMBLY AUDIT

Every inline assembly block MUST be checked for:

- Instruction validity.
- ISA availability.
- Operand correctness.
- Constraint correctness.
- Early-clobber correctness.
- Register clobbers.
- Condition-code effects.
- Memory effects.
- Stack behavior.
- Compiler-visible side effects.
- ABI implications.
- Target dialect correctness.
- Supported architecture.
- Semantic equivalence.

Unsupported or unmodeled instructions MUST remain opaque to the optimization workbench.

# APPENDIX E. REQUIRED OPTIMIZATION RECORD

Every accepted substantial optimization MUST record:

1. Component identifier.
2. Original C source.
3. Original inline assembly.
4. Original semantic contract.
5. Original compiler output.
6. Candidate C implementations.
7. Candidate assembly implementations.
8. Joint implementation alternatives.
9. Solver and semantic-model information.
10. Equivalence results.
11. Counterexamples where applicable.
12. Target architecture.
13. Compiler configuration.
14. Hardware model.
15. Benchmark methodology.
16. Performance results.
17. Regressions.
18. Final selected implementation.
19. Acceptance justification.

# APPENDIX F. FINAL GOVERNING PRINCIPLE

HPCS is a single, strict, maximum-performance engineering standard.

C and inline assembly are both optimization targets.

Neither is permitted to escape scrutiny.

The offline optimization workbench MUST examine actual C semantics and actual GNU extended inline assembly contracts, generate alternatives, verify transformations using appropriate formal methods, and benchmark accepted candidates.

The standard MUST eliminate unnecessary language complexity, unsafe programming practices, unverified assumptions, redundant machine operations, avoidable data movement, and inefficient execution structures.
