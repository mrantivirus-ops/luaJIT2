# HPCS-STD-001
# High-Performance C, Inline Assembly, and Machine-Level Engineering Standard

**Version:** 1.8.0  
**Status:** Normative Master Specification (consolidated v1.6.0 base, v1.7.0 additions, and v1.8.0 optimization-scope clarifications)  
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

HPCS defines three distinct but cooperating optimization domains:

**Domain A: C optimization**

Optimizes typed C code, expressions, dataflow, control flow, memory behavior, loops, and algorithms.

**Domain B: Inline assembly optimization**

Optimizes GNU extended assembly blocks and their machine instructions, operands, constraints, and clobbers. The assembly optimizer operates on the assembly instruction stream itself, not by treating the containing C source as the superoptimization input.

**Domain C: Joint C/assembly optimization**

Optimizes the combined computation across C and inline assembly boundaries.

All three domains are mandatory parts of the HPCS optimization architecture. Their mandatory status MUST NOT be interpreted to mean that they use identical algorithms, search spaces, proof obligations, or optimization procedures. In particular, mandatory C optimization and mandatory joint optimization do not require the C optimizer to use the assembly multi-level superoptimization procedure defined in Part 73.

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

## 25.9 Best-effort optimization obligation

C optimization is mandatory. The term *best effort* describes the limits of the optimization and proof claim; it does not make C optimization optional and does not authorize an implementation to ignore applicable HPCS optimization requirements.

The C optimizer MUST actively investigate and apply valid optimization opportunities relevant to the code, target, workload, and declared performance contract. It MUST pursue the optimization requirements of this standard, including the applicable requirements for algorithms, data representation, memory behavior, loops, vectorization, inlining, specialization, and generated-code inspection.

The C optimizer is NOT required to run the assembly multi-level superoptimization search defined in Part 73, to enumerate the entire C program search space, or to prove that its result is globally optimal or the fastest possible implementation.

Correctness remains mandatory. Every accepted C transformation MUST preserve the applicable C semantics and program contract. The workbench MUST use appropriate validation, which MAY include static analysis, differential testing, compiler cross-checking, dynamic testing, bounded formal verification, or other sound methods appropriate to the property. The absence of a proof of performance optimality MUST NOT be confused with permission to accept an incorrect transformation.

Performance is an empirical qualification matter. C candidates MUST be inspected and benchmarked under the applicable HPCS performance requirements; the optimizer is not required to produce a mathematical proof that one implementation is faster than every possible alternative.

---

# 26. Inline Assembly Optimization Workbench

## 26.1 Primary target

The assembly optimizer MUST operate directly on the GNU extended assembly instruction stream embedded within C source.

The assembly instruction stream, together with its operands, constraints, clobbers, and other compiler-visible effects, is the input to assembly optimization. The optimizer MUST parse and reason about the assembly itself. It MUST NOT treat the containing C source, C abstract syntax tree, or C compiler intermediate representation as the input to the assembly superoptimization search.

The surrounding C source MUST still be available as contextual information when needed to establish the block's compiler contract, surrounding observable behavior, and the requirements of the mandatory joint optimization domain. Contextual access to C MUST NOT change the assembly optimizer's search boundary into a C-source superoptimizer.

The optimizer MUST NOT assume that arbitrary assembly text can be safely rewritten without understanding its compiler-visible interface.

The designated HPCS assembly superoptimization engine is **STROKE**. STROKE MUST consume the extracted assembly instruction stream and its associated machine-state and compiler-contract metadata. STROKE MAY construct internal parsed, dataflow, dependency, or machine-semantic representations of that assembly. Such internal representations are implementation mechanisms; they do not make C source or compiler IR a required STROKE input.

Z3 MUST be used as the primary formal equivalence checker for supported STROKE candidate transformations, subject to the solver and proof-boundary requirements in Parts 28 and 74.

## 26.2 Extraction

The workbench MUST extract the assembly template from the C source and then pass the assembly instruction stream, rather than the C source text, to STROKE for assembly candidate generation and machine-level search.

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

Joint C/assembly optimization is mandatory. It is a distinct optimization domain, not an instruction to run STROKE's assembly multi-level search over C source or C compiler IR. The joint optimizer MUST evaluate the combined computation and its boundaries using methods appropriate to that domain. It MAY use results from the C optimizer and STROKE, but MUST NOT weaken either domain's correctness requirements.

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

For the multi-level superoptimization procedure, the search engine operates on assembly instruction streams and their machine-state semantics. It does not take C source or compiler IR as its superoptimization input.

An SMT solver alone is not a complete superoptimizer.

Candidate generation, target semantics, cost estimation, and benchmarking are separate required subsystems.

## 29.2 Search algorithms

The assembly superoptimization engine SHOULD support:

- Bounded instruction enumeration.
- Counterexample-guided inductive synthesis (CEGIS).
- Stochastic search.
- Genetic and evolutionary search.
- Search-guided assembly rewriting.
- Equality saturation over suitable machine-level or instruction-sequence representations.
- Dynamic-programming-based instruction selection.
- Target-specific cost-guided candidate exploration.
- Register-aware search.
- Dependency- and scheduling-aware search.

These techniques are requirements or recommendations for the assembly superoptimization engine as specified here. They MUST NOT be construed as a requirement that the C source optimizer or joint C/assembly optimizer use the same multi-level assembly search procedure.

## 29.3 Search domains

The assembly superoptimization engine MUST support or investigate the following machine-level domains where applicable to the target:

1. Instruction and operand selection.
2. Fixed-width machine arithmetic and bit manipulation.
3. Register-state transformations and register-only instruction blocks.
4. Address generation and effective-address formation.
5. Condition-code and flag dependencies.
6. Instruction sequences and peephole windows.
7. Basic blocks and machine-level control flow.
8. Register allocation, assignment, coalescing, and spill decisions.
9. Instruction scheduling and dependency depth.
10. SIMD and vector instruction selection and transformation.
11. Memory instruction sequences and memory-operation ordering, subject to the applicable memory model.
12. Loop bodies, unrolled loops, and software-pipelined machine-code regions.
13. Complete hot kernels and complete assembly functions.
14. Interprocedural and whole-program assembly optimization opportunities where visibility, ABI constraints, and proof boundaries permit.

C source expressions and compiler IR are not input search domains for this multi-level assembly superoptimizer. They remain within the mandatory C and joint optimization domains defined in Parts 23, 25, and 27.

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
---

# PART XXIV. PERFORMANCE QUALIFICATION AND ACCEPTANCE

# 42. Performance Qualification Authority

## 42.1 Purpose

This part establishes the mandatory process by which an implementation is declared performance-qualified. It converts optimization investigation into an enforceable acceptance process.

A component MUST NOT be described as performance-qualified solely because it uses optimized C, intrinsics, handwritten assembly, a high optimization level, a particular compiler, or a large amount of parallelism.

Performance qualification MUST be based on a declared workload, a declared target, a reproducible experiment, and measured results.

## 42.2 Performance contract

Every performance-critical component MUST have a written performance contract before optimization begins.

The contract MUST identify:

- The component and version.
- The target processor or exact target class.
- The supported ISA baseline and optional extensions.
- The ABI and operating environment.
- The workload family.
- Input-size ranges.
- Input distributions and relevant adversarial distributions.
- Initialization and steady-state boundaries.
- Whether the component is latency-bound, throughput-bound, memory-bound, branch-bound, synchronization-bound, or deadline-bound.
- The primary metric.
- Secondary metrics.
- Required percentile or worst-case guarantees.
- Correctness and numerical requirements.
- Concurrency assumptions.
- Relevant resource limits, including memory and stack limits.
- The measurement protocol.

The contract MUST distinguish requirements from observations. An observed average MUST NOT silently become a guaranteed upper bound.

## 42.3 Optimization objective declaration

Every performance-critical component MUST declare one or more optimization objectives from the following set:

1. Minimum single-operation latency.
2. Minimum dependency-chain latency.
3. Maximum single-thread throughput.
4. Maximum multicore throughput.
5. Maximum throughput under a fixed concurrency level.
6. Minimum p95, p99, p99.9, or other specified tail latency.
7. Maximum deadline-compliant throughput.
8. Minimum worst-case execution time where a valid bound is available.
9. Minimum memory traffic for a specified workload.
10. Maximum sustained memory bandwidth utilization where useful work is the limiting objective.
11. Minimum synchronization overhead.
12. Maximum deterministic execution under a specified platform model.

A component MAY have multiple objectives. Their precedence MUST be explicit. The optimizer MUST NOT collapse conflicting objectives into one undocumented score.

## 42.4 Candidate set

For each identified hot kernel, the qualification process MUST retain a meaningful candidate set. Where applicable, the set MUST include:

- A clear C23 reference implementation.
- GCC optimized C.
- Clang optimized C.
- GCC link-time optimized C.
- Clang link-time optimized C.
- Profile-guided candidates using representative training workloads.
- Compiler-intrinsic candidates.
- Handwritten assembly candidates.
- Joint C/assembly candidates.
- Algorithmically different candidates.
- Data-layout alternatives.
- Single-thread and parallel variants where concurrency is relevant.

A candidate MAY be marked non-applicable only with a technical reason. A candidate MUST NOT be omitted merely because it is inconvenient to implement.

## 42.5 Winning candidate

The selected candidate MUST be the fastest candidate that satisfies the complete correctness, numerical, security, ABI, determinism, and deployment contract for the declared workload.

A candidate that wins one microbenchmark but regresses the declared application workload MUST NOT be selected on that microbenchmark result alone.

A candidate that improves average throughput while violating a required tail-latency or deadline bound MUST be rejected.

## 42.6 No source-style preference

No preference MUST be given to C, intrinsics, or assembly based solely on source form. The selection MUST be evidence-based.

A shorter source implementation MUST NOT automatically be considered faster. A longer assembly implementation MUST NOT automatically be considered faster. An implementation MUST be judged by its complete generated behavior and measured result.

## 42.7 Qualification states

Every candidate MUST have exactly one current qualification state:

- **Unreviewed:** Candidate exists but has not completed required checks.
- **Semantically validated:** Defined behavior and declared semantics have been checked to the documented level.
- **Correctness tested:** Required tests have passed.
- **Machine-code inspected:** Generated code has been reviewed for the target.
- **Benchmark qualified:** Required performance experiments have passed.
- **Determinism qualified:** Applicable deterministic and timing analyses have passed.
- **Accepted:** All applicable requirements have passed and the candidate is approved for release.
- **Rejected:** Candidate failed a requirement or was superseded.

A state MUST NOT be skipped merely to accelerate release.

## 42.8 Evidence quality

Every acceptance claim MUST identify whether it is:

- Formally proven under a stated model.
- Statically analyzed under a stated model.
- Measured on physical hardware.
- Tested under a finite test set.
- Inferred from vendor documentation.
- Assumed but not verified.

These evidence classes MUST NOT be conflated. A finite test suite is not a proof. A static model is not a physical measurement. A benchmark is not a worst-case execution-time proof.

# 43. Performance Qualification Records

## 43.1 Mandatory record

Every accepted performance-critical component MUST have a retained qualification record containing:

1. Component identifier and source revision.
2. Performance-contract revision.
3. Original implementation.
4. Candidate implementations.
5. Compiler and linker identities and versions.
6. Complete compiler and linker command lines.
7. Target triple and ABI.
8. CPU model, stepping where available, and microcode revision where relevant.
9. ISA feature set.
10. Operating-system and kernel versions where applicable.
11. Firmware and platform configuration where relevant.
12. Input corpus identity and generation method.
13. Benchmark harness revision.
14. Warm-up protocol.
15. Trial count and duration.
16. Measurement method and counter source.
17. Raw measurements.
18. Statistical analysis.
19. Generated-code artifacts.
20. Correctness evidence.
21. Determinism evidence where applicable.
22. Regressions and known limitations.
23. Final candidate and acceptance rationale.

## 43.2 Immutable provenance

The qualification record MUST identify exact source and build inputs. A result MUST NOT be attributed to a source revision different from the one actually measured.

## 43.3 Raw data retention

Raw benchmark samples MUST be retained for important qualification decisions. Aggregated summaries alone are insufficient when the raw samples are available.

## 43.4 Requalification triggers

A component MUST be requalified after a change that can materially affect its behavior, including:

- Source changes in the component or its hot callers and callees.
- Compiler or linker changes.
- Optimization-flag changes.
- ABI changes.
- ISA-target changes.
- Microcode or firmware changes when relevant.
- Operating-system or runtime changes that affect scheduling or memory behavior.
- Data-layout changes.
- Allocator changes.
- Synchronization changes.
- Workload-distribution changes.
- Changes to timing or correctness requirements.

A project MAY define a narrower trigger only with documented evidence that the omitted change cannot affect the qualified behavior.

# 44. Performance Regression Control

## 44.1 Baseline retention

Every accepted performance-critical component MUST retain a qualified baseline. The baseline MUST include the exact binary, build metadata, workload, and measurements necessary for comparison.

## 44.2 Regression detection

Automated performance regression testing MUST be used for components with stable and repeatable benchmark environments.

The regression system MUST distinguish statistically meaningful regressions from measurement noise.

## 44.3 Regression thresholds

Thresholds MUST be derived from measurement variability and the component's performance contract. Arbitrary universal percentage thresholds MUST NOT replace statistical analysis.

## 44.4 Regression disposition

A detected regression MUST result in one of the following documented outcomes:

- The regression is fixed.
- The change is reverted.
- The baseline is intentionally revised with evidence and approval.
- The regression is accepted because a higher-priority declared requirement is improved and all hard constraints remain satisfied.

A regression MUST NOT be silently ignored.

## 44.5 Performance dashboards

Projects SHOULD retain trends for latency, throughput, code size, stack use, memory traffic, branch behavior, and other contract-relevant metrics. Dashboards MUST preserve the underlying build and workload identities.

---

# PART XXV. MICROARCHITECTURE MODELING AND ANALYSIS

# 45. Target Microarchitecture Profiles

## 45.1 Profile requirement

Every materially distinct target microarchitecture used for performance qualification MUST have a versioned target profile.

A generic ISA profile is insufficient to represent all performance properties of a specific processor implementation.

## 45.2 Profile contents

A target profile MUST record, where documented or measurable:

- Processor family and model.
- Core types in heterogeneous systems.
- Instruction-set extensions.
- Architectural register set.
- Relevant architectural state requirements.
- Decode and instruction-delivery characteristics.
- Issue and retirement characteristics.
- Execution pipelines or ports.
- Instruction latency and reciprocal throughput.
- Dependency behavior.
- Branch-prediction characteristics that are documented or experimentally characterized.
- Instruction-cache and data-cache hierarchy.
- Cache-line size.
- Cache capacities and associativity where known.
- TLB organization where known.
- Load/store resources.
- Outstanding memory-operation limits where known.
- Prefetch behavior where characterized.
- Memory-ordering model.
- Vector execution characteristics.
- Register-file constraints.
- Relevant frequency behavior.
- Heterogeneous-core migration behavior.
- Hardware counter availability and limitations.

Unknown values MUST be marked unknown. Guessed values MUST NOT be represented as architectural facts.

## 45.3 Evidence provenance

Each profile property MUST identify its source as one of:

- Architectural specification.
- Vendor optimization manual.
- Vendor instruction reference.
- Compiler target model.
- Independent measurement.
- Project measurement.
- Inference.

Inferences MUST be labeled as such.

## 45.4 Model versioning

A target profile MUST have a version, date, provenance, and change history. Updating a profile MUST NOT retroactively alter the identity of a prior benchmark record.

# 46. Front-End Engineering

## 46.1 Instruction delivery

Performance-critical code MUST be examined for instruction-delivery limitations when the workload or measurements indicate a front-end bottleneck.

The analysis SHOULD consider:

- Instruction-cache footprint.
- Instruction alignment.
- Fetch-block boundaries.
- Decode bandwidth.
- Micro-op cache behavior where present.
- Instruction fusion where documented or measured.
- Branch-target delivery.
- Taken-branch frequency.
- Indirect-branch behavior.
- Code layout and hot/cold separation.
- Excessive unrolling.
- Excessive specialization growth.

## 46.2 Code footprint

The optimizer MUST measure code-size effects of inlining, unrolling, specialization, vectorization, and dispatch expansion.

A transformation that reduces instruction count but materially worsens instruction delivery MUST be evaluated using the complete workload.

## 46.3 Alignment

Code alignment MAY be adjusted when the target and workload benefit. Alignment changes MUST be measured and MUST NOT be assumed beneficial universally.

## 46.4 Branch behavior

The optimizer SHOULD investigate branch predictability, branch direction, branch-target behavior, conditional selection, and control-flow layout where branch costs materially affect the workload.

Branchless code MUST NOT be presumed faster. It MUST be compared against a branch-based alternative when both are valid.

# 47. Execution-Engine Engineering

## 47.1 Dependency analysis

Performance-critical instruction sequences MUST be analyzed for true data dependencies, flag dependencies, address dependencies, memory dependencies, and serialization points.

## 47.2 Latency and throughput

Instruction latency and reciprocal throughput MUST be treated as distinct properties. A sequence optimized for independent throughput MUST NOT be assumed optimal for a dependency chain.

## 47.3 Resource contention

Where target information is available, candidate analysis MUST account for execution-port or pipeline contention, load/store pressure, vector-unit pressure, and other shared execution resources.

## 47.4 Instruction fusion

Instruction fusion MAY be considered where the target performs it. The optimizer MUST account for the exact supported conditions and MUST NOT rely on fusion when those conditions are not established.

## 47.5 Serialization

Serializing instructions and operations MUST be identified. Their use MUST have a defined semantic, ordering, measurement, or platform purpose.

## 47.6 Multiple independent chains

The optimizer MUST investigate whether independent work can be exposed to overlap execution latency. It MUST also account for the register pressure and code-size consequences of increasing the number of independent chains.

# 48. Hardware Counter Analysis

## 48.1 Counter use

Hardware performance counters SHOULD be used to diagnose bottlenecks when supported and reliable.

## 48.2 Counter categories

Relevant categories include:

- Retired instructions.
- Core cycles and reference cycles.
- Branches and branch misses.
- Instruction-cache events.
- Data-cache events.
- TLB events.
- Load and store events.
- Memory stalls.
- Front-end stalls.
- Backend stalls.
- Execution-resource utilization.
- Vector instruction events.
- Context switches.
- Interrupts.
- Page faults.
- NUMA traffic where exposed.
- Coherence events where exposed.

## 48.3 Counter interpretation

A counter MUST be interpreted according to its processor-specific definition. Events with similar names on different processor families MUST NOT be presumed equivalent.

## 48.4 Multiplexing

Multiplexed counter measurements MUST disclose multiplexing and scaling. A measurement with unacceptable multiplexing error MUST NOT support a precise performance claim.

## 48.5 Counter perturbation

The qualification process MUST consider whether instrumentation, sampling, tracing, or counter collection perturbs the workload. Critical timing results SHOULD be confirmed with a minimally intrusive measurement method.

## 48.6 Diagnosis, not decoration

Counter values MUST be used to test a bottleneck hypothesis. A high IPC, low IPC, or high cache-miss count MUST NOT be treated as a performance verdict in isolation.

---

# PART XXVI. ADVANCED MEMORY-SYSTEM ENGINEERING

# 49. Memory-Access Contracts

## 49.1 Access model

Every major performance-critical data structure MUST have a documented access model describing:

- Element size and alignment.
- Capacity and active length.
- Read/write ratio.
- Sequential, strided, random, or indirect access behavior.
- Temporal reuse distance where relevant.
- Thread ownership and sharing.
- Expected working-set sizes.
- Initialization and lifetime.
- Mutability.
- Relevant cache and page assumptions.

## 49.2 Data-layout candidates

Where applicable, the design MUST consider:

- Array of structures.
- Structure of arrays.
- Array of structures of arrays.
- Structure of arrays of structures.
- Compact indexed representations.
- Separate hot and cold fields.
- Padded representations for independently updated fields.
- Compressed representations where decode cost is justified by reduced memory traffic.

The selected layout MUST be justified against representative workloads.

## 49.3 Layout stability

Public binary layouts MUST NOT be changed solely for local speed without accounting for ABI, serialization, compatibility, and alignment requirements.

# 50. Cache Hierarchy Engineering

## 50.1 Working-set analysis

Hot workloads MUST have their working-set sizes estimated or measured. The analysis MUST distinguish data that fits in each relevant cache level from data that exceeds it.

## 50.2 Cache blocking and tiling

Suitable algorithms MUST be evaluated for blocking or tiling when doing so can reduce data movement or improve reuse.

Tile dimensions MUST be measured or derived from a documented target model. A tile size MUST NOT be selected from nominal cache capacity alone; associativity, competing data, prefetching, and simultaneous streams MUST be considered.

## 50.3 Cache conflicts

Conflict misses SHOULD be investigated when access patterns, strides, or measurements indicate cache-set contention.

## 50.4 Cache-line utilization

The optimizer MUST consider whether useful fields share cache lines, whether unrelated fields cause unnecessary line transfers, and whether access patterns waste transferred bytes.

## 50.5 Hot/cold separation

Hot and cold fields SHOULD be separated when this reduces the working set without creating excessive pointer indirection or additional memory operations.

## 50.6 Cache pollution

Streaming and one-pass data SHOULD be evaluated for cache-pollution effects. Non-temporal operations MAY be used only after their ordering, alignment, reuse, and target-specific behavior are validated.

## 50.7 Prefetching

Software prefetching MUST be supported by a measured hypothesis. The experiment MUST include a no-prefetch baseline and account for prefetch distance, locality, instruction overhead, cache pollution, memory-level parallelism, and target prefetcher behavior.

# 51. TLB and Virtual-Memory Engineering

## 51.1 TLB analysis

Irregular or large-working-set workloads MUST consider data-TLB and instruction-TLB behavior.

## 51.2 Page behavior

The performance contract MUST identify relevant page sizes, page placement assumptions, page faults, and memory-mapping behavior where they affect timing.

## 51.3 Huge pages

Huge pages MAY be evaluated when supported. Their use MUST be justified by measured effects and must account for allocation, fragmentation, mapping, and deployment constraints.

## 51.4 Page faults

Deadline-critical and steady-state real-time paths MUST establish whether page faults are possible. If the contract prohibits them, the implementation and deployment MUST ensure the required pages are resident before entering the critical phase.

## 51.5 Pointer chasing

Pointer-heavy structures MUST be examined for dependent-load latency. Compact indices, flat arrays, pooling, or alternative representations SHOULD be evaluated where semantically appropriate.

# 52. Memory-Level Parallelism and Load/Store Engineering

## 52.1 Outstanding operations

The optimizer MUST investigate whether independent memory operations can overlap and whether dependency chains unnecessarily serialize loads.

## 52.2 Store behavior

Relevant kernels MUST be examined for store-buffer pressure, write allocation, store forwarding, partial-line writes, read-modify-write behavior, and unnecessary write traffic.

## 52.3 Load behavior

Relevant kernels MUST be examined for dependent loads, redundant loads, alignment, access width, vector loads, gather operations, and address-generation overhead.

## 52.4 Copy and movement

Memory-copy and memory-move operations MUST be compared with appropriate compiler builtins, library routines, vectorized implementations, and architecture-specific implementations. The benchmark MUST cover relevant sizes, alignments, overlap conditions, and cache states.

## 52.5 Zero-copy

Zero-copy designs SHOULD be considered when they remove material data movement without creating worse ownership, synchronization, or locality costs.

# 53. Allocation and Object Placement

## 53.1 Allocation isolation

The existing approved-memory-subsystem requirement remains mandatory. Hot-path allocation MUST have an explicit, measured justification and a bounded execution contract.

## 53.2 Allocation strategies

Where applicable, the memory subsystem MUST evaluate fixed-capacity storage, arenas, region allocation, object pools, slabs, ring buffers, and caller-provided storage.

## 53.3 Fragmentation

Long-lived systems MUST analyze fragmentation behavior under their actual allocation and release patterns.

## 53.4 Placement

NUMA systems MUST consider first-touch behavior, CPU affinity, memory-node placement, remote access, and thread migration.

## 53.5 False sharing

Frequently written data owned by different threads MUST be examined for cache-line sharing. Padding MUST be measured because padding can increase working-set size and memory traffic.

## 53.6 DMA and device access

Systems using DMA or device-visible memory MUST document cache-coherency requirements, alignment, ownership transitions, ordering, mapping, and completion semantics. CPU cache assumptions MUST NOT be applied to device memory without platform evidence.

---

# PART XXVII. ALGORITHMIC AND DATA-ORIENTED OPTIMIZATION

# 54. Algorithmic Qualification

## 54.1 Algorithm before instruction tuning

Every major performance-critical algorithm MUST be reviewed for asymptotic complexity and avoidable work before instruction-level tuning is accepted as the primary optimization.

## 54.2 Required alternatives

Where relevant, the investigation MUST consider:

- Alternative asymptotic algorithms.
- Incremental algorithms.
- Precomputation and lookup approaches.
- Divide-and-conquer approaches.
- Iterative approaches.
- Cache-aware algorithms.
- Cache-oblivious algorithms.
- Work-efficient parallel algorithms.
- Data-parallel algorithms.
- Sparse versus dense representations.
- Compressed versus uncompressed representations.
- Specialized small-input algorithms.
- General large-input algorithms.

## 54.3 Complexity claims

Complexity claims MUST identify the relevant input parameters and assumptions. Average-case, expected, amortized, and worst-case complexity MUST be distinguished.

## 54.4 Algorithmic lower bounds

Where a known lower bound or information constraint applies, the optimization record SHOULD identify it. A claimed approach to an algorithmic lower bound MUST state the model under which the bound applies.

## 54.5 Avoidable work

The implementation MUST investigate whether it can avoid computing values that are not observed, avoid materializing intermediate results, avoid repeated traversal, and avoid unnecessary conversion or copying.

# 55. Data-Oriented Design

## 55.1 Data as an optimization target

Data representation MUST be treated as an optimization target equal in importance to instruction selection.

## 55.2 Representation review

For major structures, the review MUST examine:

- Bytes per element.
- Alignment and padding.
- Cache-line density.
- Number of memory streams.
- Pointer indirection.
- Branching during traversal.
- Vectorization potential.
- Mutation pattern.
- Sharing and ownership.
- Serialization and ABI constraints.

## 55.3 Specialization

Specialized representations MAY be used for common workload shapes. Specialization MUST have explicit preconditions and a correct fallback for inputs outside those preconditions.

## 55.4 Dispatch

Dispatch overhead MUST be included in benchmarks. A specialized kernel MUST NOT be evaluated without including the cost of selecting and entering it when that cost occurs in the real workload.

## 55.5 Data transformation cost

A representation that accelerates a kernel but requires expensive conversion MUST be evaluated across the complete producer-consumer pipeline.

# 56. Loop and Iteration Engineering

## 56.1 Loop transformations

Suitable loops MUST be considered for:

- Loop-invariant code motion.
- Strength reduction.
- Induction-variable simplification.
- Loop interchange.
- Loop fusion.
- Loop fission.
- Loop peeling.
- Loop unrolling.
- Loop tiling.
- Software pipelining.
- Vectorization.
- Predication.
- Reduction restructuring where numerical rules permit.

## 56.2 Legality

Every loop transformation MUST preserve dependencies, aliasing behavior, exception behavior, memory ordering, and numerical requirements.

## 56.3 Unrolling

Unrolling MUST be measured against code footprint, instruction delivery, register pressure, branch overhead, and tail cost. Full unrolling MUST NOT be presumed optimal.

## 56.4 Trip counts

The optimizer SHOULD exploit known or bounded trip counts when this can improve generated code. Any trip-count assumption MUST be enforced by the interface or checked at runtime.

## 56.5 Loop versioning

Loop versioning MAY be used to separate common fast cases from general cases. Dispatch cost, code size, and fallback correctness MUST be included in qualification.

---

# PART XXVIII. WHOLE-PROGRAM AND BINARY OPTIMIZATION

# 57. Whole-Program Optimization

## 57.1 Scope

Performance qualification MUST consider the complete relevant call graph and dataflow path, not only isolated leaf functions.

## 57.2 Required investigations

Where supported by the toolchain, the project MUST investigate:

- Link-time optimization.
- Profile-guided optimization.
- Sample-guided optimization.
- Function and loop specialization.
- Devirtualization.
- Inlining and outlining.
- Interprocedural constant propagation.
- Dead-code elimination.
- Identical-code folding where semantically safe.
- Function cloning.
- Hot/cold partitioning.
- Call-graph layout.
- Profile-guided code layout.
- Binary reordering.

## 57.3 Representative profiles

PGO profiles MUST represent the declared deployment workload. Training inputs MUST include relevant common paths and must not omit important error, boundary, or adversarial paths when those paths affect correctness or required timing.

## 57.4 Profile validity

A profile MUST be associated with the source revision, compiler configuration, and workload that generated it. Stale or mismatched profiles MUST NOT be used without documented justification.

## 57.5 Inlining

Inlining decisions MUST account for call overhead, constant propagation, register pressure, instruction-cache footprint, instruction delivery, and code-size growth.

Inlining MUST NOT be treated as universally beneficial.

## 57.6 Outlining

Outlining MAY reduce code footprint or improve instruction delivery. Its call overhead and effects on optimization visibility MUST be measured.

# 58. Binary Inspection and Post-Link Optimization

## 58.1 Final-binary authority

The final linked binary MUST be inspected for performance-critical releases. Source-level intent MUST NOT substitute for final-binary evidence.

## 58.2 Required inspection

Inspection SHOULD include:

- Disassembly of hot functions.
- Call and branch targets.
- Relocations where relevant.
- Alignment and section placement.
- Unexpected library calls.
- Stack-frame size.
- Register spills and reloads.
- Unintended scalarization.
- Unintended copies.
- Unexpected runtime checks.
- ISA usage.
- Unintended instruction sequences.

## 58.3 Post-link optimization

Post-link optimizers MAY be evaluated when their transformations are supported and their output remains verifiable and reproducible. Their output MUST be re-tested and re-benchmarked.

## 58.4 Binary provenance

The exact binary hash MUST be retained with its qualification record.

## 58.5 Reproducibility

Binary layout can vary with toolchain, linker, build order, and environment. The build record MUST capture enough information to reproduce or explain relevant differences.

---

# PART XXIX. DETERMINISTIC AND REAL-TIME EXECUTION

# 59. Determinism Model

## 59.1 Determinism is an explicit contract

Every component with a determinism requirement MUST state exactly what must be deterministic.

The contract MUST distinguish:

- Functional determinism: identical permitted inputs and state produce identical specified outputs.
- Bitwise numerical determinism: specified computations produce identical bit patterns.
- Ordering determinism: externally visible operations occur in a specified order.
- Scheduling determinism: task execution order or schedule is constrained.
- Timing determinism: execution time is bounded within a specified interval or upper bound.
- Resource determinism: memory, stack, queue, and other resource use is bounded.
- Failure determinism: specified failures produce defined and bounded outcomes.

A component MAY require several forms simultaneously.

## 59.2 Determinism scope

A determinism claim MUST identify the platform, compiler, build, runtime, input domain, and environmental assumptions under which it holds.

## 59.3 No false guarantees

A low observed variance MUST NOT be described as a worst-case timing guarantee. A fixed thread count MUST NOT be described as deterministic scheduling. A fixed random seed MUST NOT be treated as sufficient proof of reproducibility when other sources of nondeterminism remain.

## 59.4 Nondeterminism inventory

Every deterministic component MUST inventory relevant sources of nondeterminism, including:

- Thread scheduling.
- Interrupts and exceptions.
- Preemption.
- Cache and TLB state.
- Memory contention.
- NUMA placement.
- Device and DMA completion.
- Asynchronous I/O.
- Clock and timer behavior.
- Dynamic frequency changes where timing guarantees depend on them.
- Floating-point environment.
- Random-number generation.
- Concurrent update ordering.
- Unspecified iteration order.
- Allocator state.
- Page faults.
- Runtime and operating-system services.

Each source MUST be eliminated, bounded, controlled, or explicitly accepted in the contract.

# 60. Worst-Case Execution-Time Engineering

## 60.1 WCET requirement

A component with a hard real-time deadline MUST have a justified worst-case execution-time analysis appropriate to its platform and assurance requirements.

A percentile measurement MUST NOT substitute for a WCET bound.

## 60.2 Analysis methods

WCET analysis MAY combine:

- Static control-flow analysis.
- Loop-bound analysis.
- Path analysis.
- Abstract interpretation.
- Processor timing models.
- Cache and pipeline analysis.
- Measurement-based timing analysis.
- Platform-specific interference analysis.

The method MUST state its assumptions and limitations.

## 60.3 Control-flow bounds

Every loop in a hard real-time path MUST have a justified finite iteration bound or a justified progress and timeout contract. Recursion remains prohibited under the existing C profile. Dynamic dispatch and callbacks MUST have bounded targets and execution behavior.

## 60.4 Input bounds

All input-dependent execution paths MUST have bounded input sizes or a documented execution limit. Unbounded parsing, search, retry, or queue-drain behavior MUST NOT occur in a hard real-time path.

## 60.5 Hardware timing model

The timing analysis MUST identify whether the processor model supports a defensible timing bound. If undocumented or variable hardware behavior prevents a sound bound, the analysis MUST state that limitation rather than manufacture a precise number.

## 60.6 Measurement role

Measurements MAY validate or challenge a timing model. Measurements alone MUST NOT establish a universal worst-case bound unless the applicable assurance method explicitly permits and justifies that inference.

# 61. Interrupt and Exception Engineering

## 61.1 Interrupt contract

Every interrupt handler MUST have a documented maximum execution budget, allowed operations, stack requirements, and interaction with shared state.

## 61.2 Bounded handlers

Interrupt handlers SHOULD perform only bounded, time-critical work. Deferred work MUST have a defined queue capacity, overflow behavior, and scheduling policy.

## 61.3 Interrupt latency

Systems with interrupt-latency requirements MUST define the measurement and analysis boundary, including masking, nesting, priority, entry, prologue, handler execution, and return behavior.

## 61.4 Shared data

Interrupt-shared data MUST use a synchronization method valid for the target and language model. `volatile` alone MUST NOT be treated as synchronization.

## 61.5 Critical sections

Every critical section MUST have a bounded duration or a documented reason why a bound is unavailable. Critical sections MUST NOT contain unbounded loops, blocking I/O, unbounded allocation, or unbounded callbacks.

# 62. Scheduling and Blocking Analysis

## 62.1 Task model

Real-time tasks MUST declare period, deadline, release behavior, execution budget, priority, blocking behavior, and resource dependencies as applicable.

## 62.2 Schedulability

A hard real-time system MUST have a schedulability argument appropriate to its scheduling policy and task model.

## 62.3 Priority inversion

Shared-resource access MUST be analyzed for priority inversion. The selected protocol MUST be documented and validated against the target runtime.

## 62.4 Blocking operations

Blocking operations MUST NOT occur in paths whose contract forbids blocking. Any permitted blocking operation MUST have a bounded timeout or a justified system-level bound.

## 62.5 Work queues

Queues in deterministic paths MUST have fixed or bounded capacity, explicit overflow behavior, and bounded enqueue/dequeue behavior.

## 62.6 Busy waiting

Busy waiting MUST have a defined termination condition and maximum bound where required. Unbounded spinning remains prohibited.

# 63. Memory and Stack Determinism

## 63.1 Stack bounds

Every real-time task and interrupt path MUST have a documented maximum stack requirement. The analysis MUST account for call depth, compiler-generated frames, spills, saved registers, interrupt nesting, and applicable ABI requirements.

## 63.2 Dynamic allocation

Dynamic allocation MUST NOT occur in a hard real-time path unless the allocator's execution-time and fragmentation behavior are bounded and formally or empirically justified to the required assurance level. Fixed-capacity allocation is preferred where it satisfies the system contract.

## 63.3 Page residency

Hard real-time paths MUST establish the page-residency policy. Page faults MUST be excluded or included in the timing bound.

## 63.4 Memory initialization

Initialization required for deterministic execution MUST be completed before the critical phase. Lazy initialization MUST NOT unexpectedly occur in a deadline-critical path.

## 63.5 Resource exhaustion

Every bounded resource MUST have a deterministic exhaustion policy. Silent overflow, unbounded retry, and indefinite waiting are prohibited.

# 64. Numerical Determinism

## 64.1 Numerical contract

Numerically sensitive components MUST specify whether they require bitwise reproducibility, bounded error, monotonicity, stability, or another explicit property.

## 64.2 Floating-point environment

Rounding mode, exception behavior, denormal handling, contraction, and relevant floating-point control state MUST be established and documented.

## 64.3 Parallel reductions

Parallel floating-point reductions MUST specify whether result ordering is fixed. If bitwise reproducibility is required, the reduction structure and execution order MUST be deterministic or use an appropriate reproducible algorithm.

## 64.4 Compiler options

Fast-math and reassociation options MUST NOT be used where they violate the numerical or determinism contract.

## 64.5 Cross-platform reproducibility

Bitwise identity across different processor families MUST NOT be claimed unless the complete arithmetic and library behavior has been specified and verified for those targets.

# 65. Concurrency Determinism

## 65.1 Data-race freedom

Every concurrent implementation MUST be data-race-free under the applicable language and platform memory models.

## 65.2 Atomic ordering

Atomic ordering MUST be the weakest ordering proven sufficient for correctness. The proof MUST account for the complete synchronization protocol, not an isolated operation.

## 65.3 Deterministic ordering

When externally visible ordering matters, the implementation MUST impose and verify that ordering. Incidental scheduler order MUST NOT be relied upon.

## 65.4 Lock-free and wait-free claims

Lock-free, wait-free, and obstruction-free claims MUST identify the exact operation and progress guarantee. A lock-free label MUST NOT be used to imply bounded completion for every thread.

## 65.5 Bounded contention

Real-time concurrent structures MUST have a contention and progress analysis. Unbounded retry loops are prohibited in hard real-time paths.

## 65.6 Reproducible parallel execution

Where deterministic replay is required, the system MUST define how task creation, synchronization events, inputs, and externally visible effects are recorded or controlled.

---

# PART XXX. EMBEDDED AND BARE-METAL EXECUTION

# 66. Embedded Target Profile

## 66.1 Target declaration

Every embedded deployment MUST declare the exact processor core, core revision where available, clock configuration, memory map, memory technologies, bus topology, peripheral set, interrupt controller, ABI, toolchain, startup code, and execution environment.

## 66.2 Architecture coverage

In addition to x86-64 and AArch64 profiles, projects targeting other architectures MUST define a corresponding architecture profile. Relevant examples include Arm M-profile and RISC-V profiles. The existence of an architecture profile MUST NOT imply that every extension is available on every implementation.

## 66.3 Core-specific properties

The target profile MUST distinguish architectural guarantees from implementation-specific timing, pipeline, cache, flash, SRAM, and bus properties.

## 66.4 Clock configuration

The clock tree and relevant clock-domain relationships MUST be documented where they affect execution timing. Dynamic clock changes MUST be controlled or included in timing analysis.

# 67. Memory-Mapped I/O and Device Semantics

## 67.1 Device memory

Memory-mapped device regions MUST be identified separately from ordinary cacheable memory. Access width, alignment, ordering, and permitted operations MUST follow the platform specification.

## 67.2 Volatile

`volatile` MAY be used where required to express implementation-defined or platform-defined device access semantics. It MUST NOT be used as a substitute for atomicity, inter-thread synchronization, or a hardware memory barrier.

## 67.3 Accessors

Device access SHOULD be isolated behind typed accessors that encode permitted widths, ordering, and side effects. Accessors MUST NOT silently introduce unbounded work.

## 67.4 Read and write side effects

The implementation MUST account for registers with read-to-clear, write-one-to-clear, write-only, reserved-bit, or other side-effect semantics. Ordinary read-modify-write sequences MUST NOT be used unless the device contract permits them.

## 67.5 Ordering

Compiler barriers, architectural barriers, cache maintenance, and device completion mechanisms MUST be distinguished. The correct mechanism MUST be selected from the platform contract.

# 68. DMA and Cache Coherency

## 68.1 Ownership protocol

Every DMA buffer MUST have an explicit CPU/device ownership protocol. The protocol MUST define when each side may read or write the buffer.

## 68.2 Cache maintenance

Non-coherent systems MUST perform the required cache clean, invalidate, or equivalent operations at the correct ownership transitions. Cache-maintenance ranges MUST respect platform alignment and granularity.

## 68.3 Ordering and completion

The implementation MUST use the platform-defined ordering and completion mechanism. A CPU memory fence MUST NOT be presumed to complete a DMA transaction.

## 68.4 Buffer constraints

DMA buffers MUST satisfy addressability, alignment, size, boundary, and lifetime constraints of the device and interconnect.

## 68.5 Deterministic completion

If DMA completion is deadline-sensitive, the system MUST establish a bounded completion model or explicitly state that completion time is not bounded by the software contract.

# 69. Flash, SRAM, and Bus Engineering

## 69.1 Memory technology profile

The target profile MUST identify relevant flash, SRAM, external memory, cache, and bus characteristics.

## 69.2 Flash execution

Code executing from flash MUST account for wait states, line fills, prefetch behavior, bank conflicts, and concurrent read/program/erase restrictions where applicable.

## 69.3 SRAM placement

Hot data and timing-critical code MAY be placed in faster memory regions when supported. The placement decision MUST include linker-script and startup implications and MUST be verified in the final image.

## 69.4 Bus contention

DMA, accelerators, peripherals, debug access, and other bus masters MUST be considered when they can interfere with CPU timing or memory bandwidth.

## 69.5 Linker layout

The final memory map MUST be inspected. Section placement, alignment, load address, execution address, initialized data, zero-initialized data, and reserved regions MUST match the target contract.

# 70. Startup, Interrupt Vectors, and Runtime

## 70.1 Startup verification

Startup code MUST establish stack pointers, memory regions, data initialization, zero initialization, vector tables, processor mode, and required architectural state according to the target specification.

## 70.2 Runtime initialization

The runtime MUST NOT introduce hidden initialization or allocation into timing-critical execution. Initialization order MUST be explicit.

## 70.3 Interrupt vector placement

Vector tables and handlers MUST meet alignment, placement, and entry requirements of the target architecture.

## 70.4 Minimal runtime

A bare-metal build MAY omit general-purpose runtime facilities where they are unnecessary. Every omitted facility MUST be accounted for in the system design, including error handling and initialization.

## 70.5 Stack and heap layout

The linker configuration MUST define stack and heap regions and MUST prevent overlap with statically allocated sections. Stack and heap boundaries MUST be checked in the final memory image.

---

# PART XXXI. COMPILER AND SUPEROPTIMIZER ENGINEERING

# 71. Compiler Configuration Qualification

## 71.1 Compiler identity

Every release MUST identify compiler, assembler, linker, runtime library, binutils or equivalent tools, and target-specific support package versions.

## 71.2 Independent compiler profiles

GCC and Clang MUST be treated as independent implementation profiles. Results from one MUST NOT be assumed to apply to the other.

## 71.3 Optimization flags

Every optimization flag MUST be recorded and classified by its effects on language semantics, floating-point behavior, aliasing, code generation, target ISA, link-time optimization, and profiling.

## 71.4 Target flags

Target flags MUST accurately describe the deployment processor. The build MUST NOT enable instructions that may execute on unsupported hardware unless runtime dispatch prevents their execution.

## 71.5 Runtime dispatch

Runtime feature dispatch MUST check all required CPU and operating-system state. Dispatch itself MUST be correct, bounded where required, and included in performance measurements.

## 71.6 Compiler defects

A compiler miscompilation or suspected miscompilation MUST be reduced to a reproducible test case where practical, recorded, and handled through a documented workaround or toolchain update. A workaround MUST NOT rely on undefined behavior.

# 72. Intermediate Representation Analysis

## 72.1 IR inspection

For important hot kernels, the workbench SHOULD inspect compiler intermediate representations at relevant optimization stages.

## 72.2 IR properties

The analysis SHOULD examine:

- Control-flow graph structure.
- SSA values and phi nodes.
- Memory dependencies.
- Alias information.
- Loop structure.
- Vectorization decisions.
- Inlining decisions.
- Devirtualization.
- Constant propagation.
- Dead-code elimination.
- Lowering decisions.
- Target-specific instruction selection.

## 72.3 IR comparison

GCC and LLVM IR MUST NOT be compared by superficial textual similarity. The comparison MUST focus on semantic operations, dependencies, and final generated behavior.

## 72.4 Missed optimization records

When a compiler fails to perform an expected optimization, the workbench SHOULD retain a reduced source case, the relevant IR, the final assembly, and the target-specific reason for the expected transformation.

## 72.5 Compiler IR is not the STROKE input

Compiler IR inspection under this Part is a diagnostic and analytical facility for compiler configuration, C optimization, and joint optimization. It MAY help identify missed compiler optimizations or explain generated code.

Compiler IR MUST NOT be a required input to STROKE's multi-level assembly superoptimization. STROKE MUST operate on the assembly instruction stream and its machine-level semantic model. STROKE MAY maintain internal representations derived from that assembly, but MUST NOT depend on GCC GIMPLE, GCC RTL, LLVM IR, or another compiler's IR to perform its assembly search.

# 73. Superoptimizer Search Architecture

## 73.1 Multi-level assembly search

HPCS multi-level superoptimization is the assembly optimization procedure performed by STROKE. It operates directly on the assembly instruction stream supplied by the developer or extracted from a GNU extended inline assembly block.

The multi-level search MUST be assembly-centered and target-specific. It MUST NOT require C source, a C abstract syntax tree, or compiler-generated IR as its search input. It MAY use internal machine-level semantic, dataflow, dependency, control-flow, or cost representations constructed from the assembly being optimized.

The assembly search SHOULD operate across the following levels, as applicable:

1. **Instruction and operand level:** instruction selection, operand forms, immediate forms, register forms, addressing modes, and instruction substitution.
2. **Instruction-sequence level:** peephole windows, instruction fusion, redundant instruction elimination, and equivalent sequence synthesis.
3. **Basic-block level:** complete basic-block instruction selection, scheduling, control-flow effects, and local dataflow.
4. **Machine-state and dependency level:** register-state transitions, flags, memory effects, implicit operands, dependency graphs, and instruction-level parallelism.
5. **Register-allocation level:** physical register assignment, register coalescing, live-range management, spill and reload decisions, and register-pressure trade-offs.
6. **Instruction-scheduling level:** latency hiding, throughput, resource contention, dependency depth, and target-specific instruction ordering.
7. **SIMD and vector level:** vector instruction selection, lane transformations, vector-width decisions, predication, and scalar/vector alternatives.
8. **Loop level:** loop-body optimization, unrolling, software pipelining, loop-carried dependencies, and loop control.
9. **Hot-kernel and function level:** optimization of complete hot kernels and complete assembly functions, including interactions among their basic blocks.
10. **Interprocedural and whole-program assembly level:** cross-function opportunities where assembly visibility, ABI rules, linkage, and the defined proof boundary permit safe optimization.

A search level MAY be skipped only when it is inapplicable to the target, input, or declared contract, and the reason MUST be recorded. The optimizer MUST NOT claim to have explored a level that it did not examine.

## 73.2 Search-space correctness

Every search space MUST define its instruction set, target-feature assumptions, machine-state model, side effects, permitted transformations, compiler-visible constraints where applicable, memory model, exception behavior, and termination criteria.

A candidate MUST preserve all modeled observable behavior and all applicable assembly and compiler contracts. The search MUST account for explicit and implicit operands, register state, flags, memory effects, control flow, architectural state, and ABI requirements.

## 73.3 Cost functions

Cost functions MUST be target-specific and versioned. They SHOULD model instruction latency, reciprocal throughput, execution-port or execution-resource usage, dependency depth, register pressure, spills, code footprint, memory behavior, branch behavior, and relevant pipeline constraints.

Static cost functions MAY guide search but MUST NOT replace physical measurement during final qualification. The cost model MUST NOT be treated as proof that a candidate is faster.

## 73.4 Search diversity

STROKE SHOULD retain diverse candidates when they occupy different latency, throughput, code-size, register-pressure, memory-traffic, or determinism trade-offs.

## 73.5 Search budgets

Search budgets MUST be explicit and reproducible. Search termination due to time, memory, solver limits, or candidate limits MUST be recorded. A search that stops early MUST NOT claim exhaustive optimality.

## 73.6 Candidate minimization

The workbench SHOULD minimize failing or promising candidates to simplify proof, diagnosis, and review.

## 73.7 Search reproducibility

Randomized or heuristic search MUST record seeds, parameters, tool versions, target-model versions, and stopping conditions. Reproducibility MUST be tested where the search method claims deterministic replay.

## 73.8 C and joint-optimization boundary

The C optimizer defined in Part 25 remains mandatory and MUST optimize C to the applicable HPCS requirements. It is not required to use STROKE's multi-level assembly search or to prove that its C output is globally optimal or the fastest possible implementation.

The joint optimizer defined in Part 27 also remains mandatory. It MUST optimize and qualify the combined C/assembly computation, but this requirement does not turn the joint optimizer into a C-source multi-level superoptimizer. It MAY consume and evaluate results produced by the C optimizer and STROKE.

# 74. Semantic Model Requirements

## 74.1 C semantics

The semantic model MUST represent the relevant C abstract-machine behavior, including integer promotions, overflow, pointer operations, object lifetime, effective type and aliasing constraints, sequencing, volatile access, atomics, and observable behavior.

## 74.2 Assembly semantics

The machine model MUST represent all relevant explicit and implicit operands, flags, register state, memory effects, exceptions, control flow, and architectural state.

## 74.3 Compiler contract

GNU extended assembly constraints and clobbers MUST be modeled as part of the compiler contract. Proving that instruction text computes a value is insufficient if the compiler is permitted to allocate operands or reorder memory differently from the assembly author's assumptions.

## 74.4 Undefined and implementation-defined behavior

The workbench MUST distinguish undefined, unspecified, implementation-defined, and defined behavior. It MUST NOT treat undefined behavior as an unconstrained optimization license for source rewriting.

## 74.5 Concurrency

A sequential bit-vector model MUST NOT be treated as proof of concurrent correctness. Concurrency transformations require a model appropriate to the C memory model and target memory model.

## 74.6 Proof boundary

Every proof MUST state the boundary of the modeled program, environmental assumptions, and unmodeled effects. A proof of a basic block MUST NOT be presented as proof of the enclosing function or complete application.

## 74.7 Semantic correctness versus performance optimality

A formal equivalence proof establishes only the semantic property represented by its model and assumptions. It does not prove that a candidate is faster, has lower latency, achieves higher throughput, or is globally optimal.

For STROKE assembly candidates, Z3 MUST be used to verify supported semantic-equivalence obligations before a candidate is accepted as formally verified. Performance superiority MUST be established through the performance qualification and measurement requirements of this standard.

For C optimization, semantic correctness MUST be preserved and appropriately validated, but a formal proof of global performance optimality is not required. The C optimizer MUST still perform mandatory best-effort optimization to the applicable HPCS requirements, as specified in Part 25.9.

---

# PART XXXII. PERFORMANCE MEASUREMENT AND EXPERIMENTAL METHOD

# 75. Benchmark Design

## 75.1 Representative workload

Every benchmark MUST use inputs representative of the declared deployment workload. It MUST also include boundary and worst-relevant-case inputs where these affect correctness or timing guarantees.

## 75.2 Benchmark validity

The benchmark MUST measure the intended work. It MUST prevent dead-code elimination or unintended constant folding from removing the operation being measured, without adding artificial overhead that dominates the result.

## 75.3 Harness overhead

Harness overhead MUST be measured or bounded. For very short kernels, batching or an appropriate measurement method MUST be used, and the method MUST be documented.

## 75.4 Warm-up

The benchmark MUST define whether warm-up is used and what state it is intended to establish. Warm-up MUST NOT hide required cold-start performance when cold-start behavior is part of the contract.

## 75.5 Cache-state scenarios

Where relevant, benchmarks MUST distinguish hot-cache, warm-cache, and cold or streaming scenarios. Cache state MUST be established through a documented method rather than assumed.

## 75.6 Input variation

Benchmarks MUST avoid using only a single convenient input when data-dependent branches, cache behavior, or algorithmic paths vary with input.

## 75.7 End-to-end confirmation

Kernel-level gains MUST be confirmed in the complete application or a representative integrated workload before they are claimed as application-level improvements.

# 76. Statistical Method

## 76.1 Repeated trials

Significant comparisons MUST use repeated independent trials. Trial count MUST be sufficient to characterize observed variability and the minimum improvement of interest.

## 76.2 Distribution reporting

Latency measurements SHOULD report a distribution, including median and relevant tail percentiles. Throughput measurements SHOULD report central tendency and variability.

## 76.3 Confidence and uncertainty

The analysis MUST report uncertainty using a method appropriate to the sample distribution and experimental design. The method MUST be specified.

## 76.4 Outliers

Outliers MUST NOT be discarded without a predefined, justified rule. Both raw and filtered results SHOULD be retained when filtering is used.

## 76.5 Effect size

A performance claim MUST report the magnitude of the measured change, not merely whether a statistical test crossed a threshold.

## 76.6 Multiple comparisons

When many candidates are compared, the selection process MUST account for the risk of choosing a spurious winner due to repeated testing. Final candidates SHOULD be remeasured in an independent confirmation run.

## 76.7 Noise floor

The benchmark system MUST establish its practical noise floor. Improvements below that floor MUST be described as inconclusive, not as demonstrated speedups.

# 77. Environment Control

## 77.1 Environment record

The benchmark environment MUST record CPU model, core type, frequency policy, operating system, kernel, firmware where relevant, compiler, linker, ABI, memory configuration, NUMA placement, process affinity, thread affinity, and competing system load where available.

## 77.2 Affinity

Thread and process affinity SHOULD be controlled for repeatable measurements. The selected policy MUST match the intended deployment behavior or be clearly identified as a diagnostic condition.

## 77.3 Frequency and thermal state

Frequency and thermal behavior MUST be monitored or controlled to the degree necessary for the claim. A fixed-frequency laboratory result MUST NOT be represented as a result under uncontrolled deployment frequency behavior.

## 77.4 System interference

Background processes, interrupts, context switches, and virtual-machine scheduling MUST be considered when they can materially affect the measurement.

## 77.5 Virtualization

Virtualized measurements MUST identify the hypervisor and relevant virtual CPU configuration. They MUST NOT be treated as bare-metal measurements.

## 77.6 Sustained testing

Long-running workloads SHOULD be tested long enough to expose steady-state behavior, thermal changes, allocator behavior, and performance drift. The duration MUST be justified by the workload and contract; a fixed short run MUST NOT be presumed sufficient for every system.

# 78. Latency and Throughput Protocols

## 78.1 Latency

Latency MUST be measured from explicitly defined start and completion events. Queueing delay, dispatch delay, synchronization delay, and service time MUST be distinguished where relevant.

## 78.2 Tail latency

Tail-latency claims MUST include a sufficiently large sample and a stated percentile method. A percentile MUST NOT be presented as a hard maximum.

## 78.3 Throughput

Throughput MUST identify concurrency, batching, input size, completion definition, and whether setup or teardown costs are included.

## 78.4 Saturation curves

Parallel services and kernels SHOULD be measured across relevant concurrency levels to identify saturation, contention, and scaling limits.

## 78.5 Single-thread baseline

Parallel speedup MUST be compared against a qualified single-thread baseline using the same semantic work and equivalent measurement boundaries.

---

# PART XXXIII. BUILD, RELEASE, AND DEPLOYMENT DETERMINISM

# 79. Reproducible Build Requirements

## 79.1 Build identity

Every release MUST identify all source revisions, generated source, compiler and linker versions, flags, environment variables that affect output, target configuration, and relevant build tools.

## 79.2 Reproducibility target

The project MUST state whether it requires bit-for-bit reproducible binaries, reproducible semantic output, or merely traceable builds. These are distinct properties.

## 79.3 Deterministic generation

Code generators, table generators, and source transformation tools MUST have deterministic inputs and outputs when reproducible generation is required.

## 79.4 Build timestamps and paths

Build timestamps, absolute paths, random identifiers, and environment-derived values MUST be controlled or normalized when bitwise reproducibility is required.

## 79.5 Link order

Link order and archive-member selection MUST be controlled where they affect the binary or its performance.

## 79.6 Build verification

Reproducible-build claims MUST be tested by independent builds and binary comparison. The comparison method MUST identify permitted differences, if any.

# 80. Runtime Configuration

## 80.1 Configuration identity

Performance and determinism qualification MUST record runtime configuration that affects execution, including thread count, affinity, allocator configuration, page policy, CPU feature dispatch, scheduling policy, and relevant environment variables.

## 80.2 Configuration validation

Required runtime settings MUST be validated at startup. Missing or invalid settings MUST cause a defined failure or a documented safe fallback.

## 80.3 No hidden adaptive behavior

Adaptive behavior that changes algorithms, thread counts, allocation strategies, or execution paths MUST be documented. If determinism is required, adaptation MUST be bounded and included in the contract.

## 80.4 Startup cost

Startup, initialization, and first-use costs MUST be measured separately when they matter to the deployment contract.

# 81. Release Qualification

## 81.1 Release gate

A release MUST NOT ship with an unqualified performance-critical component unless a documented exception is approved under the project's governing process.

## 81.2 Final artifact

The exact release binary MUST pass applicable correctness, ABI, architecture, performance, and determinism checks.

## 81.3 Target coverage

Every supported target profile MUST be tested or analyzed according to its declared requirements. Results from one processor family MUST NOT be generalized to another without evidence.

## 81.4 Rollback

A release process MUST retain the last qualified implementation and provide a rollback path for performance or determinism regressions where the deployment environment supports rollback.

---

# PART XXXIV. HARDWARE-SPECIFIC QUALIFICATION AND CONFORMANCE

# 82. Hardware Qualification Matrix

## 82.1 Matrix requirement

Every project MUST maintain a matrix of supported target processors and deployment configurations.

## 82.2 Matrix fields

The matrix MUST identify:

- Processor and core model.
- Core revision where available.
- ISA baseline and extensions.
- ABI.
- Compiler profile.
- Operating system or bare-metal environment.
- Memory configuration.
- Required performance contracts.
- Required determinism contracts.
- Qualification status.
- Known limitations.

## 82.3 No extrapolation

A candidate qualified on one microarchitecture MUST NOT automatically be qualified on another microarchitecture implementing the same ISA.

## 82.4 Heterogeneous systems

Heterogeneous processors MUST be qualified per relevant core type when performance or timing differs materially. Migration between core types MUST be controlled or included in the performance and timing contract.

## 82.5 Feature dispatch coverage

Every runtime-dispatched implementation MUST be tested on each dispatch path. Unsupported paths MUST fail safely and MUST NOT execute unsupported instructions.

# 83. Architecture Profile Extensions

## 83.1 General rule

Architecture profiles MUST describe actual architectural and platform behavior. The following requirements establish profile structure; they do not claim that every listed feature exists on every implementation.

## 83.2 Arm M-profile

An Arm M-profile target definition MUST identify the exact core and revision, supported instruction set, optional DSP or floating-point extensions, interrupt architecture, memory protection features, vector extension availability where applicable, memory map, flash and SRAM characteristics, exception-entry behavior, interrupt priorities, stack model, and applicable ABI.

Performance analysis MUST consider flash wait states, bus contention, interrupt preemption, exception entry and return, and the core's documented pipeline behavior.

## 83.3 RISC-V

A RISC-V target definition MUST identify the base ISA, XLEN, endianness, ABI, privilege environment, and every enabled extension. It MUST identify the actual implemented microarchitecture rather than infer performance from the ISA name.

The profile MUST account for vector extension availability and vector length where relevant, atomic extension availability, compressed instructions, cache and memory behavior, and platform-specific interrupt and timer mechanisms.

Unsupported or optional extensions MUST NOT be assumed present.

## 83.4 Additional architectures

Additional architectures MAY be added through versioned profiles. Each profile MUST define register state, ABI, instruction semantics, memory model, synchronization, compiler support, performance model, and applicable determinism analysis.

# 84. Conformance Audits

## 84.1 Audit requirement

A project claiming HPCS conformance MUST maintain an auditable record of all applicable requirements.

## 84.2 Requirement mapping

Each requirement MUST map to one or more of:

- Source-level enforcement.
- Static analysis.
- Compiler diagnostic.
- Build-system enforcement.
- Formal verification.
- Test evidence.
- Benchmark evidence.
- Hardware qualification.
- Manual review.

## 84.3 Non-applicability

A non-applicable requirement MUST identify the feature or behavior that does not exist and provide a technical explanation. Convenience is not a valid reason for non-applicability.

## 84.4 Exceptions

An exception MUST identify the requirement, scope, rationale, risks, compensating controls, owner, approval, and expiration or review condition. Exceptions MUST NOT waive fundamental correctness, memory safety, or declared hard real-time guarantees.

## 84.5 Audit reproducibility

Audit tools and versions MUST be recorded. Automated findings MUST be retained with the source revision they analyzed.

---
# PART XXXV. COMPREHENSIVE C AND ASSEMBLY PROHIBITION REGISTER

# 85. Universal C and Assembly Anti-Pattern Prohibitions

## 85.1 Authority and Scope

This section establishes additional mandatory prohibitions governing all production C23 and GNU extended inline assembly.

Its purpose is to eliminate unsafe, incorrect, misleading, unnecessarily inefficient, nonportable, compiler-hostile, ABI-violating, and difficult-to-verify implementation practices.

The prohibitions apply to:

- Handwritten C source.
- Handwritten inline assembly.
- Compiler-specific extensions.
- Macros and generated C source.
- Generated inline assembly.
- Architecture-specific implementations.
- SIMD implementations.
- Atomic and synchronization implementations.
- Memory-management implementations.
- Optimization-generated candidates.
- C and assembly interfaces.

This section supplements Parts II through VII and MUST NOT be interpreted as weakening any existing requirement.

A prohibited practice MUST NOT become acceptable merely because it produces faster benchmark results.

A narrowly permitted exception elsewhere in HPCS MUST satisfy the applicable exception and conformance requirements. No exception may authorize undefined behavior, incorrect compiler contracts, ABI violations, data races, or invalid machine-state transitions.

## 85.2 Universal Semantic Violations

The following practices are prohibited:

1. Relying on undefined behavior to obtain a performance advantage.
2. Relying on unspecified evaluation results where program correctness depends on a particular result.
3. Relying on undocumented implementation behavior.
4. Relying on undocumented compiler behavior.
5. Relying on accidental register assignments.
6. Relying on accidental instruction scheduling.
7. Relying on accidental stack layout.
8. Relying on undocumented object representation.
9. Relying on unverified alignment.
10. Relying on unverified pointer provenance.
11. Relying on unverified aliasing assumptions.
12. Relying on undefined integer conversions or arithmetic.
13. Relying on uninitialized register or memory contents.
14. Relying on compiler behavior that changes between optimization levels.
15. Relying on a particular compiler's behavior without declaring that compiler as part of the implementation contract.
16. Treating successful compilation as proof of correctness.
17. Treating successful testing as proof that undefined behavior is absent.
18. Treating formal equivalence under an incomplete semantic model as proof of complete program equivalence.
19. Treating a successful benchmark as justification for violating the language or architecture contract.
20. Treating an instruction's apparent simplicity as evidence of correctness or performance superiority.

Every implementation MUST have a valid semantic basis for its behavior.

## 85.3 Prohibited C Source Engineering Practices

### 85.3.1 Macro abuse

The following are prohibited:

- Macros that evaluate arguments multiple times when the caller could supply side effects.
- Macros that conceal modifications to their arguments.
- Macros that conceal control flow.
- Macros that conceal function-like calls with unexpected side effects.
- Macros that introduce undeclared dependencies.
- Macros that modify variables outside their documented scope.
- Macros that create temporary identifiers with collision risks.
- Macros that silently change type semantics.
- Macros that depend on accidental operator precedence.
- Macros that conceal pointer arithmetic or memory accesses.
- Macros that imitate language constructs while changing their evaluation behavior.
- Macros that redefine language keywords or reserved identifiers.
- Macros that silently override platform or compiler definitions.

Complex computational behavior MUST use explicitly typed functions or other auditable mechanisms.

### 85.3.2 Expression abuse

The following are prohibited:

- Expressions with multiple side effects on the same object without defined sequencing.
- Expressions whose behavior depends on evaluation order not guaranteed by C.
- Obscured integer promotions.
- Obscured narrowing conversions.
- Unnecessary chained assignments in computational expressions.
- Hidden pointer modifications.
- Hidden memory writes.
- Arithmetic whose intermediate range cannot be established.
- Conditional expressions that conceal incompatible conversion behavior.
- Unnecessary implicit conversions between integers, pointers, and floating-point types.
- Dependence on signed overflow for loop termination.
- Dependence on invalid shift behavior.
- Dependence on arithmetic wraparound where the language does not guarantee it.

Performance-critical expressions MUST have understandable type, range, and evaluation semantics.

### 85.3.3 Misuse of volatile

The following are prohibited:

- Using `volatile` as a substitute for atomic operations.
- Using `volatile` as a substitute for mutexes.
- Using `volatile` as a substitute for memory barriers.
- Using `volatile` to repair data races.
- Marking ordinary computational variables volatile to prevent compiler optimization.
- Marking entire data structures volatile without an access contract.
- Using volatile accesses as proof of inter-thread visibility.
- Adding volatile qualifiers to conceal incorrect optimization assumptions.

Volatile access MUST have a documented purpose, such as an applicable hardware or externally observable access contract.

### 85.3.4 Initialization and state abuse

The following are prohibited:

- Reading uninitialized local variables.
- Reading uninitialized heap memory as application data.
- Reading uninitialized padding bytes.
- Using partially initialized objects without an explicit validity contract.
- Treating uninitialized memory as a performance optimization.
- Reusing storage without respecting object lifetime.
- Assuming a constructor or initialization routine has been called without establishing that fact.
- Depending on global initialization order across translation units.
- Using stale references after object replacement.
- Allowing object state to become inconsistent during initialization.

### 85.3.5 Error-handling abuse

The following are prohibited:

- Ignoring errors from operations that can fail.
- Ignoring allocation failure.
- Ignoring I/O failure where the result matters.
- Ignoring synchronization failures.
- Returning success after an incomplete operation.
- Using arbitrary sentinel values without an unambiguous contract.
- Using assertions as the sole validation mechanism for untrusted input.
- Depending on assertions for required release-build behavior.
- Continuing execution after an unrecoverable invariant violation without an established recovery mechanism.
- Silently converting errors into valid-looking results.
- Replacing explicit error propagation with undocumented global error state.

Every failure path MUST have defined behavior.

## 85.4 Pointer, Type, and Object Representation Abuse

The following are prohibited:

1. Dereferencing null pointers.
2. Dereferencing dangling pointers.
3. Accessing objects outside their lifetime.
4. Performing out-of-bounds memory accesses.
5. Forming or using invalid pointer arithmetic.
6. Using one-past pointers as dereferenceable pointers.
7. Treating arbitrary integer values as valid pointers.
8. Reconstructing pointers through unsupported integer transformations.
9. Dereferencing pointers without satisfying alignment requirements.
10. Accessing objects through incompatible effective types.
11. Violating strict-aliasing requirements.
12. Modifying genuinely const objects.
13. Treating arbitrary byte sequences as valid typed objects.
14. Assuming pointer arithmetic can cross object boundaries.
15. Keeping pointers into movable storage without tracking relocation.
16. Using stale references after container modification.
17. Using arbitrary structure layouts as serialized formats.
18. Comparing object representations when padding makes the comparison invalid.
19. Assuming structures have identical layouts across unrelated ABI environments.
20. Assuming pointers have a particular width without a target contract.

Pointer tagging, custom object representations, and specialized memory layouts MUST have explicit representation, lifetime, alignment, and provenance contracts.

## 85.5 Prohibited Memory and Resource Practices

The following are prohibited:

- Unbounded stack consumption.
- Unbounded memory consumption.
- Allocation without capacity planning in bounded-resource components.
- Allocation-size calculations susceptible to unchecked overflow.
- Hidden allocation in hot computational paths.
- Repeated allocation and release where a valid reusable-storage implementation is available and superior.
- Fragmentation-producing allocation patterns left uninvestigated in performance-critical systems.
- Untracked ownership transfer.
- Multiple owners independently releasing the same allocation.
- Use-after-free.
- Double-free.
- Memory leaks in components with a defined lifetime and resource-release contract.
- Reallocation while dependent pointers remain untracked.
- Incorrectly aligned SIMD buffers.
- Reading beyond an allocated vector tail.
- Writing beyond an allocated vector tail.
- Assuming padding provides valid accessible storage.
- Assuming an allocation has more capacity than requested.
- Using memory after failed initialization.
- Uncontrolled temporary buffers in inner loops.

Every allocation MUST have a defined ownership, capacity, alignment, lifetime, and release policy.

## 85.6 Prohibited Concurrency Practices

The following are prohibited:

1. Data races.
2. Unsynchronized shared mutable state.
3. Volatile-based thread synchronization.
4. Incorrect atomic memory ordering.
5. Using relaxed atomics where stronger synchronization is required.
6. Using sequentially consistent atomics unnecessarily when a weaker valid ordering is established.
7. Incorrect double-checked locking.
8. Lock-free algorithms with unverified progress assumptions.
9. Incorrect compare-and-swap retry logic.
10. Uncontrolled ABA-sensitive algorithms.
11. Spinlocks without bounded or justified progress behavior.
12. Busy-waiting without a defined termination condition.
13. Locks held across callbacks with uncontrolled reentrancy.
14. Locks held across unnecessary blocking operations.
15. Lock-order inversions.
16. Synchronization implemented through undocumented compiler behavior.
17. Assuming atomic operations are automatically lock-free.
18. Assuming a processor fence creates a valid C-level happens-before relationship.
19. Assuming a compiler barrier provides hardware synchronization.
20. Unbounded concurrent queues where the system contract requires bounded resource use.

Assembly-based synchronization MUST establish correctness under both the C memory model and the target architecture's memory-ordering requirements.

## 85.7 Prohibited GNU Extended Inline Assembly Practices

### 85.7.1 Incorrect assembly contracts

The following are absolutely prohibited:

- Modifying an input-only operand.
- Omitting a required output operand.
- Declaring a modified operand as input-only.
- Incorrectly declaring read/write operands.
- Omitting required tied-operand constraints.
- Omitting required early-clobber constraints.
- Using incorrect register constraints.
- Using incorrect immediate constraints.
- Using incorrect operand widths.
- Omitting modified-register clobbers.
- Omitting condition-code clobbers.
- Omitting required memory effects.
- Declaring registers as clobbered when they are actually required as live outputs without modeling the dependency correctly.
- Assuming compiler-generated register allocations.
- Assuming particular operands cannot overlap without constraints establishing that fact.
- Accessing memory that is invisible to the compiler's operand and clobber model.
- Relying on implicit operands without modeling them.
- Relying on implicit architectural state without modeling it.

Every assembly block MUST describe its complete compiler-visible interface.

### 85.7.2 Assembly volatility abuse

The following are prohibited:

- Using `volatile` merely to prevent an assembly block from being optimized away when its actual semantics are incorrectly described.
- Using `volatile` to conceal missing output operands.
- Using `volatile` to conceal missing memory effects.
- Using `volatile` to force arbitrary instruction placement.
- Using `volatile` as a hardware memory fence.
- Using `volatile` as a substitute for atomic synchronization.
- Using empty volatile assembly as a substitute for correct program dependencies.
- Marking pure computational assembly volatile without a documented semantic reason.

An assembly block MUST accurately describe its behavior regardless of whether it is volatile.

### 85.7.3 Register misuse

The following are prohibited:

- Hardcoding registers that the compiler may allocate to unrelated live operands.
- Modifying compiler-managed registers without declaring the modification.
- Assuming caller-saved registers contain particular values.
- Assuming callee-saved registers can be modified without preserving the applicable ABI contract.
- Using fixed registers without appropriate constraints.
- Leaving partially modified register values when the output contract requires the complete value.
- Assuming register aliases are independent.
- Ignoring partial-register behavior.
- Ignoring vector-register width relationships.
- Ignoring register pressure introduced by assembly constraints.
- Destroying live values through undeclared register dependencies.
- Depending on flags left over from unrelated instructions.

The register allocator MUST be treated as an active participant in extended inline assembly compilation.

### 85.7.4 Memory-effect misuse

The following are prohibited:

- Omitting memory constraints for accessed memory that requires compiler visibility.
- Using blanket memory clobbers to conceal an incorrectly modeled interface.
- Adding unnecessary memory clobbers without investigating their optimization impact.
- Treating a compiler memory barrier as a processor fence.
- Treating a processor fence as a complete C synchronization operation.
- Assuming ordinary loads and stores are automatically atomic.
- Assuming aligned access is automatically synchronized.
- Assuming a memory operation cannot fault without establishing that property.
- Accessing an object without satisfying its applicable alignment and lifetime requirements.
- Reordering memory operations contrary to the required memory model.

Precise memory operands SHOULD be used whenever they correctly express the operation.

### 85.7.5 Hidden control flow

The following are prohibited:

- Branching out of an assembly block without an accurately represented control-flow contract.
- Branching into unrelated assembly or C code.
- Returning directly from ordinary inline assembly.
- Hiding calls inside assembly.
- Modifying the return address.
- Modifying the stack frame without an approved platform-level implementation mechanism.
- Using undocumented jumps.
- Depending on fallthrough into unrelated assembly.
- Introducing untracked exception paths.
- Using basic assembly to conceal compiler-visible side effects inside ordinary functions.

### 85.7.6 Assembly template and directive abuse

The following are prohibited:

- Embedding arbitrary section changes in ordinary inline assembly.
- Defining externally visible symbols through ordinary function-local inline assembly.
- Modifying assembler or linker state in a way that affects unrelated compilation units.
- Using non-unique local labels that can collide after inlining or duplication.
- Mixing assembler dialects without explicit compiler support.
- Using incorrect operand escaping.
- Using textual substitution as a substitute for instruction parsing.
- Embedding undocumented raw instruction encodings.
- Creating compiler-invisible dependencies through assembly symbols.
- Depending on source-order placement of unrelated assembly blocks.
- Introducing untracked relocation or symbol assumptions.

Assembly directives and specialized encodings MUST be isolated to mechanisms with a defined assembler, compiler, linker, and ABI contract.

## 85.8 Prohibited Stack and Architectural-State Manipulation

Ordinary GNU extended inline assembly MUST NOT:

1. Leave RSP or SP modified.
2. Leave frame-pointer state corrupted.
3. Modify the stack without an accurately supported contract.
4. Perform hidden stack allocation.
5. Leave unmatched push/pop operations.
6. Break required stack alignment.
7. Assume the presence of a red zone where the applicable ABI does not guarantee it.
8. Assume the red zone remains available across calls.
9. Modify return-address storage.
10. Change preserved registers without respecting compiler and ABI requirements.
11. Leave the x86 direction flag in an unexpected state.
12. Modify floating-point control state without a documented contract.
13. Modify AArch64 FPCR or FPSR without a documented contract.
14. Modify MXCSR without preserving the required environment.
15. Modify thread-local architectural state without an explicit platform contract.
16. Modify privileged processor state.
17. Change execution modes without an approved platform-specific mechanism.
18. Leave untracked vector or predicate state modifications.
19. Violate architecture-specific register reservations.
20. Leave architectural state inconsistent with the declared function contract.

All architectural state modified by assembly MUST either be accurately modeled, restored, or explicitly transferred through a supported interface.

## 85.9 ISA and Instruction-Selection Violations

The following are prohibited:

- Executing instructions unsupported by the qualified processor.
- Assuming an optional ISA extension exists because another processor supports it.
- Executing unsupported vector instructions without feature dispatch.
- Ignoring operating-system vector-state requirements.
- Using privileged instructions in ordinary user-mode code.
- Using unsupported instruction encodings.
- Depending on undocumented instruction behavior.
- Using instructions with undefined or unpredictable operands.
- Ignoring instruction exceptions relevant to the program contract.
- Assuming instruction availability from marketing names alone.
- Assuming instruction latency is identical across microarchitectures.
- Assuming an instruction's throughput from one processor applies to another.
- Using processor-specific instructions without a declared target profile.

Runtime dispatch MUST guarantee that unsupported instruction paths cannot execute.

## 85.10 Prohibited Compiler and Build Manipulation

The following practices are prohibited:

- Disabling warnings globally to conceal defects.
- Suppressing diagnostics instead of correcting the underlying problem.
- Disabling strict aliasing to accommodate invalid pointer usage.
- Enabling fast-math without a compatible numerical contract.
- Using compiler optimization flags that invalidate defined program behavior.
- Applying unjustified function-specific optimization attributes.
- Using false function purity declarations.
- Using false const-function declarations.
- Using false cold, hot, or branch-probability annotations.
- Using false vectorization directives.
- Using false loop-independence directives.
- Disabling sanitizers or instrumentation to conceal defects.
- Depending on compiler-specific behavior without declaring the compiler profile.
- Using incompatible compiler flags across translation units in violation of ABI or language consistency.
- Linking incompatible ABI implementations.
- Using inconsistent structure packing across an interface.
- Assuming LTO preserves an undocumented behavior.
- Assuming PGO profiles remain representative after material workload changes.

Compiler settings MUST represent valid implementation assumptions, not instructions to ignore defects.

## 85.11 Prohibited Security Practices

The following are prohibited:

1. Unvalidated untrusted input.
2. Unbounded memory operations using untrusted lengths.
3. Integer overflow in security-sensitive allocation or bounds calculations.
4. Trusting external pointer values.
5. Trusting externally supplied object representations without validation.
6. Format-string injection.
7. Use-after-free in security-sensitive code.
8. Out-of-bounds access.
9. Secret-dependent memory access where the security contract requires constant-time execution.
10. Secret-dependent control flow where the security contract requires constant-time execution.
11. Treating branchless source code as automatic proof of constant-time behavior.
12. Treating ordinary benchmark results as proof of side-channel resistance.
13. Assuming speculative execution cannot expose sensitive data.
14. Using ordinary memory clearing when secure erasure is required.
15. Exposing uninitialized memory to external interfaces.
16. Using incorrect cryptographic arithmetic.
17. Assuming compiler optimization preserves constant-time properties without validating generated machine code.
18. Using unreviewed assembly for cryptographic primitives.

Security-sensitive C and assembly MUST satisfy the applicable threat model and generated-code requirements.

## 85.12 Prohibited Performance Engineering Practices

The following practices are prohibited in performance-qualified implementations:

- Optimizing based exclusively on intuition.
- Assuming handwritten assembly is automatically faster than compiler-generated code.
- Assuming fewer instructions necessarily means better performance.
- Assuming fewer branches necessarily means better performance.
- Assuming branchless code is always faster.
- Assuming SIMD is always faster.
- Assuming wider SIMD is always faster.
- Assuming loop unrolling is always beneficial.
- Assuming inlining always improves performance.
- Assuming prefetching always improves performance.
- Assuming fewer memory accesses always improve the complete workload without measuring the resulting implementation.
- Assuming a particular cache layout is optimal across processors.
- Assuming an instruction latency table proves whole-kernel performance.
- Optimizing a microbenchmark that does not represent the deployment workload.
- Ignoring register spills introduced by an optimization.
- Ignoring instruction-cache growth.
- Ignoring address-generation pressure.
- Ignoring memory-bandwidth limits.
- Ignoring dependency chains.
- Ignoring synchronization overhead.
- Ignoring compiler-generated code around inline assembly.
- Accepting an assembly block without examining its surrounding C implementation.
- Replacing a compiler intrinsic with assembly without comparative evidence.
- Maintaining redundant specialized implementations without a measurable or architectural justification.

Every substantial performance transformation MUST be evaluated against a valid reference implementation.

Correctness MUST be established before performance results can qualify a candidate.

## 85.13 Prohibition Against Evasion

No implementation may evade an HPCS prohibition by changing its apparent representation.

In particular:

- A prohibited operation hidden inside a macro remains prohibited.
- A prohibited operation introduced by generated source remains prohibited.
- A prohibited operation introduced by an inline assembly template remains prohibited.
- A prohibited operation introduced by compiler-specific attributes remains prohibited.
- A prohibited operation introduced by a function pointer remains prohibited.
- A prohibited operation introduced by a linker or assembler mechanism remains prohibited.
- A prohibited operation introduced through an external library remains subject to the applicable interface and implementation requirements.
- A prohibited operation introduced by an optimizer-generated candidate remains prohibited.

The actual compiled and executed behavior MUST be considered, not merely the visible spelling of the source.

## 85.14 Catch-All Engineering Prohibition

Any programming practice MUST be rejected when it satisfies one or more of the following conditions:

1. It violates ISO C23 semantics or an explicitly declared and supported language extension.
2. It violates the target ISA contract.
3. It violates the applicable ABI.
4. It introduces undefined behavior.
5. It introduces an unmodeled compiler-visible side effect.
6. It depends on an undocumented assumption.
7. It invalidates memory or object-lifetime guarantees.
8. It invalidates concurrency correctness.
9. It invalidates security requirements.
10. It makes correctness dependent on accidental compiler output.
11. It conceals an error or invalid state.
12. It introduces unnecessary machine-state dependencies without justification.
13. It cannot satisfy the required verification obligations.
14. It introduces a known defect that has not been corrected.

A programming technique MUST NOT be accepted simply because it is common, widely copied, or used by an existing high-performance project.

## 85.15 Mandatory Enforcement

HPCS implementations MUST enforce this section through a combination of:

- C23 compiler diagnostics.
- Static analysis.
- Prohibited-feature detection.
- Macro and preprocessor inspection.
- Pointer and lifetime analysis.
- Integer-range analysis.
- Allocation and ownership analysis.
- Concurrency analysis.
- Inline assembly parsing.
- Operand-constraint validation.
- Register-clobber validation.
- Architectural-state validation.
- ABI verification.
- Generated-machine-code inspection.
- Differential testing.
- Property-based testing.
- Sanitizer testing where applicable.
- Formal verification where applicable.
- Hardware-specific qualification.

The audit MUST inspect preprocessed source and generated assembly where necessary to detect violations concealed by macros, extensions, attributes, generated code, or inline assembly.

Every detected violation MUST be:

1. Corrected.
2. Rejected as an invalid implementation.
3. Or handled through an explicitly permitted, documented exception satisfying the governing conformance requirements.

A passing benchmark MUST NOT override a failed correctness or conformance audit.

**Final requirement:** HPCS MUST prohibit unsafe, incorrect, unverifiable, compiler-hostile, ABI-violating, and unjustifiably inefficient C and assembly practices throughout the entire implementation. Neither language, abstraction level, optimization technique, nor source-generation mechanism provides an exemption from these requirements.

---
# APPENDIX G. PERFORMANCE CONTRACT TEMPLATE

Every performance-critical component SHOULD use the following template as a starting point.

```text
Component identifier:
Component revision:
Owner:
Target processor(s):
Core type(s):
ISA baseline:
Optional ISA extensions:
ABI:
Compiler and linker profiles:
Operating environment:

Workload description:
Input-size range:
Input distribution:
Concurrency level:
Initialization boundary:
Steady-state definition:
Cold-start requirements:

Primary objective:
Secondary objectives:
Latency requirement:
Throughput requirement:
Tail-latency requirement:
Deadline requirement:
WCET requirement:
Memory-traffic requirement:
Stack limit:
Working-set limit:

Functional correctness contract:
Numerical contract:
Concurrency contract:
Determinism contract:
Failure contract:

Benchmark harness revision:
Measurement method:
Warm-up method:
Trial count:
Trial duration:
Statistical method:
Noise floor:
Raw-data location:

Candidate implementations:
Selected implementation:
Generated-code evidence:
Formal or static evidence:
Hardware measurement evidence:
Known limitations:
Qualification state:
Approval:
```

---

# APPENDIX H. REQUIRED PERFORMANCE QUALIFICATION MATRIX

Every important hot kernel MUST maintain a matrix similar to the following. Non-applicable candidates MUST include a reason.

| Candidate | Correctness | Machine-code inspection | Latency | Throughput | Tail behavior | Determinism | Status |
|---|---|---|---|---|---|---|---|
| Reference C | Required | Required | Required | Required | As applicable | As applicable | Pending |
| GCC optimized C | Required | Required | Required | Required | As applicable | As applicable | Pending |
| Clang optimized C | Required | Required | Required | Required | As applicable | As applicable | Pending |
| GCC LTO | Required | Required | Required | Required | As applicable | As applicable | Pending |
| Clang LTO | Required | Required | Required | Required | As applicable | As applicable | Pending |
| PGO candidate | Required | Required | Required | Required | As applicable | As applicable | Pending |
| Intrinsic candidate | Required | Required | Required | Required | As applicable | As applicable | Pending |
| Assembly candidate | Required | Required | Required | Required | As applicable | As applicable | Pending |
| Joint candidate | Required | Required | Required | Required | As applicable | As applicable | Pending |
| Alternative algorithm | Required | Required | Required | Required | As applicable | As applicable | Pending |

---

# APPENDIX I. REQUIRED MICROARCHITECTURE INVESTIGATION CHECKLIST

For every significant hot kernel, the investigation MUST consider the applicable items below and record why any item is not relevant.

## I.1 Front end

- Instruction count.
- Static code size.
- Instruction-cache footprint.
- Fetch and decode limits.
- Branch count and behavior.
- Indirect branches.
- Code alignment.
- Hot/cold layout.
- Inlining growth.
- Unrolling growth.

## I.2 Execution engine

- Dependency-chain latency.
- Independent instruction throughput.
- Execution-resource contention.
- Flag dependencies.
- Address-generation pressure.
- Load/store issue pressure.
- Vector execution pressure.
- Serialization points.
- Instruction fusion assumptions.

## I.3 Registers

- Live-range lengths.
- General-purpose register pressure.
- Vector register pressure.
- Predicate or mask register pressure.
- Fixed-register requirements.
- ABI preservation.
- Spills and reloads.
- Rematerialization opportunities.

## I.4 Memory

- Working-set size.
- Cache-level behavior.
- Cache-line utilization.
- Cache conflicts.
- TLB behavior.
- Page faults.
- Dependent loads.
- Memory-level parallelism.
- Store-buffer pressure.
- Store forwarding.
- Prefetch behavior.
- NUMA placement.
- Coherence traffic.

## I.5 Parallel execution

- Scaling curve.
- Work granularity.
- Synchronization frequency.
- Queue contention.
- False sharing.
- Thread placement.
- Core heterogeneity.
- Shared-cache contention.
- Memory-bandwidth saturation.
- Progress guarantees.

---

# APPENDIX J. DETERMINISM AND REAL-TIME QUALIFICATION CHECKLIST

For every component with determinism or deadline requirements, the project MUST consider the applicable items below.

## J.1 Functional and numerical determinism

- Input domain is bounded and specified.
- Output semantics are specified.
- Floating-point environment is specified.
- Reduction order is specified where required.
- Randomness is controlled where required.
- Iteration order is specified where observable.
- Failure behavior is specified.

## J.2 Timing

- Deadline is specified.
- WCET method is specified.
- Loop bounds are justified.
- Input-dependent paths are bounded.
- Interrupt interference is considered.
- Preemption is considered.
- Cache and memory effects are considered.
- Bus and device interference are considered.
- Clock and frequency assumptions are specified.
- Measurement is not misrepresented as a proof.

## J.3 Resources

- Stack bounds are established.
- Allocation behavior is bounded.
- Queue capacities are fixed or bounded.
- Overflow behavior is defined.
- Page-fault behavior is controlled.
- Initialization is completed before the critical phase where required.
- Failure and recovery paths are bounded where required.

## J.4 Concurrency

- Data races are absent.
- Atomic ordering is justified.
- Locking behavior is analyzed.
- Priority inversion is addressed.
- Retry loops are bounded where required.
- Task scheduling assumptions are explicit.
- Shared-resource interference is analyzed.

---

# APPENDIX K. OPTIMIZATION DECISION RECORD

Every substantial optimization SHOULD retain a decision record with the following structure.

```text
Optimization identifier:
Affected component:
Source revision:
Target profile:

Observed bottleneck:
Evidence supporting bottleneck:
Competing hypotheses:

Original implementation:
Candidate implementation:
Transformation description:
Semantic assumptions:
Compiler assumptions:
Architecture assumptions:

Correctness method:
Formal result:
Test result:
Generated-code review:

Benchmark workload:
Benchmark method:
Raw result reference:
Statistical result:
Latency effect:
Throughput effect:
Tail effect:
Determinism effect:
Resource effect:

Regressions:
Trade-offs:
Known limitations:
Decision:
Reviewer:
Date:
```

---

# APPENDIX L. GOVERNING PERFORMANCE AND DETERMINISM PRINCIPLES

1. Correctness is a hard constraint, not a performance trade-off.
2. Defined language behavior MUST be preserved.
3. The complete compiler contract MUST be preserved.
4. The complete ABI and platform contract MUST be preserved.
5. The actual target processor is the final authority for measured performance.
6. The declared workload, not an isolated attractive microbenchmark, determines whether an optimization is useful.
7. Algorithmic work elimination takes precedence over polishing avoidable work.
8. Data movement MUST be treated as a first-class cost.
9. C, intrinsics, and assembly MUST compete on equal semantic and measurement terms.
10. A static cost model is a search aid, not a substitute for physical measurement.
11. A benchmark is evidence about sampled executions, not automatically a worst-case guarantee.
12. A timing guarantee MUST have a defensible platform and analysis model.
13. Determinism MUST be defined precisely and verified at the required level.
14. Every optimization claim MUST be reproducible and traceable.
15. Unknown behavior MUST be identified as unknown, not disguised as certainty.
16. Complexity is acceptable only when its performance, correctness, or determinism benefit is demonstrated.
17. No source construct is inherently fast merely because it looks low-level.
18. No instruction is inherently optimal outside its target and workload context.
19. No performance result is valid without its workload, build, hardware, and measurement provenance.
20. HPCS seeks the maximum practically achievable useful performance while preserving the declared deterministic behavior and all correctness constraints.

---

# APPENDIX M. VERSION 1.7.0 AMENDMENT AND PRECEDENCE

## M.1 Version

This document is HPCS-STD-001 version 1.7.0. It retains the complete HPCS-STD-001 version 1.6.0 normative body and adds Parts XXIV through XXXIV and Appendices G through M.

## M.2 Supersession

Where a requirement in Parts XXIV through XXXIV or Appendices G through M directly conflicts with a requirement in the retained version 1.6.0 body, the newer requirement governs for version 1.7.0.

## M.3 C feature restrictions

The version 1.6.0 C feature prohibition register remains the default production profile. A project-specific exception to a listed feature MAY be approved only when:

- The feature is defined by the selected language or explicitly isolated compiler extension.
- Its exact semantics are documented.
- It does not invalidate safety, ABI, numerical, concurrency, or determinism requirements.
- Its use has a bounded and reviewable scope.
- Its generated code is inspected when performance-critical.
- Its performance or engineering benefit is demonstrated where the exception is justified on performance grounds.
- The exception is recorded under the conformance audit process.

A feature MUST NOT be banned or permitted on the unsupported assertion that its spelling alone determines performance. The existing default prohibitions remain in force unless a specific exception is approved.

## M.4 No energy-efficiency objective

HPCS-STD-001 version 1.7.0 does not establish energy efficiency, energy per operation, performance per watt, battery life, or power minimization as optimization objectives or conformance requirements. Power, thermal, and frequency characteristics MAY be measured when necessary to explain or qualify execution performance and timing determinism. Such measurements MUST NOT create an energy-efficiency acceptance objective.

## M.5 Determinism precedence

Where a performance optimization conflicts with an explicitly declared hard determinism, deadline, WCET, or resource-bound requirement, the determinism or hard-bound requirement MUST take precedence. Where no such requirement exists, the project MUST optimize according to its declared performance contract.

## M.6 No universal optimum claim

No implementation may claim to be universally optimal across all processors, compiler versions, input distributions, and operating environments. Claims MUST be scoped to the qualified target and workload.

## M.7 No reduced conformance tiers

Version 1.7.0 retains one unified standard with no reduced conformance tiers. Architecture and workload profiles describe applicable engineering requirements; they do not waive universal correctness requirements.

---

# APPENDIX N. VERSION 1.8.0 OPTIMIZATION-SCOPE CLARIFICATION AND PRECEDENCE

## N.1 Version

This document is HPCS-STD-001 version 1.8.0. It retains the complete normative requirements of version 1.7.0 except where this appendix and the explicitly revised provisions in Parts 23 through 29 and 72 through 74 clarify or supersede their interpretation.

## N.2 Preservation of mandatory optimization domains

Version 1.8.0 preserves all three mandatory optimization domains defined in Part 23.2:

1. C optimization.
2. Inline assembly optimization.
3. Joint C/assembly optimization.

Nothing in this version makes any of these domains optional. The domains remain distinct and MUST each be performed according to their applicable requirements.

## N.3 Meaning of best-effort C optimization

Best-effort C optimization is still mandatory optimization. It requires active optimization to the applicable HPCS requirements, including investigation and application of valid opportunities relevant to the target and workload.

Best effort does not require multi-level assembly superoptimization over C source, exhaustive enumeration of the C program's possible implementations, or a formal proof of global performance optimality. It does not relax semantic correctness. Accepted C transformations MUST preserve program semantics and MUST be validated using methods appropriate to the property being established.

Performance claims MUST be supported by the measurement and qualification provisions of HPCS. No mathematical proof that an implementation is the fastest possible implementation is required.

## N.4 STROKE and direct assembly optimization

STROKE is the designated HPCS assembly superoptimization engine. It MUST operate directly on the assembly instruction stream, including assembly extracted from GNU extended inline assembly blocks. It MUST NOT require C source or compiler IR as the input to its multi-level assembly search.

C source and compiler-visible metadata MAY be consulted to establish the contract surrounding an embedded assembly block and to support the separate mandatory joint optimization domain. Such context MUST NOT change the assembly search input from assembly into C source.

Z3 is the primary formal equivalence checker for supported STROKE candidate transformations. All proof limitations, assumptions, semantic-model requirements, and proof boundaries remain applicable.

## N.5 Scope of multi-level superoptimization

Multi-level superoptimization applies to the assembly search described in Part 73. It covers machine-level representations and search levels such as instruction selection, instruction sequences, basic blocks, machine-state dataflow, register allocation, instruction scheduling, SIMD selection, loops, complete hot kernels, complete assembly functions, and applicable interprocedural or whole-program assembly opportunities.

Multi-level assembly superoptimization is not an additional optimization domain and MUST NOT be interpreted as a requirement to run the same search procedure over C source or C compiler IR.

## N.6 Joint optimization remains mandatory

The mandatory joint C/assembly optimization domain remains in force. It MUST evaluate the combined computation and relevant boundaries. It MAY use optimized C and assembly candidates as inputs. It is not required to prove global optimality of the combined program through STROKE's multi-level assembly search.

## N.7 Correctness and performance are separate obligations

Semantic correctness is a mandatory acceptance condition. Performance is established through target- and workload-specific measurement and qualification. A semantic-equivalence proof is not a performance proof, and a measured performance improvement is not a semantic-correctness proof. Both obligations MUST be addressed using their appropriate methods.

## N.8 Offline execution and persistent accepted source

The restrictions in Part 24 against invoking SMT solvers during ordinary compilation or application execution remain in force. STROKE and Z3 operate in the offline optimization workbench. Accepted assembly transformations MUST be materialized into maintained, reviewable source before ordinary builds. Ordinary builds consume the accepted source and MUST NOT rerun the offline superoptimization search or solver verification merely to reproduce an unchanged accepted result.

## N.9 Precedence

Where the clarifications in this appendix or the explicitly revised provisions in Parts 23 through 29 and 72 through 74 conflict with an earlier interpretation of the v1.7.0 text, the v1.8.0 clarification governs. All other v1.7.0 requirements remain in force.
