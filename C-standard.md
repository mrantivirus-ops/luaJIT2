# HPCS-STD-001
# High-Performance C, Assembly, and Compiler Optimization Standard

**Version:** 1.5.0  
**Status:** Normative Master Specification  
**Classification:** Maximum-Performance Systems Engineering  
**Primary Language:** ISO C23  
**Inline Assembly:** GNU Extended Assembly  
**Standalone Assembly:** GNU Assembler syntax, architecture-specific  
**Compiler Families:** GCC and Clang/LLVM  
**HPCS Optimizing Compiler:** Compiler-owned machine-code optimization backend  
**Mandatory Architectures:** x86-64 and AArch64  
**Optimization Objective:** Maximum Practical Hardware Performance  
**Formal Optimization:** Compiler-Integrated SMT Assembly Superoptimization  
**Verification:** Formal, Differential, Property-Based, and Empirical  
**Conformance:** One Unified Standard; No Tiers

---

# PART I. AUTHORITY AND ENGINEERING PHILOSOPHY

# 0. Document Authority

## 0.1 Scope

This document defines the complete HPCS engineering standard.

It governs:

- C23 language usage.
- C language feature restrictions.
- Source-code architecture.
- Data representation.
- Memory management.
- Pointer and aliasing behavior.
- Compiler configuration.
- Compiler-generated machine code.
- GNU extended inline assembly.
- Standalone assembly.
- x86-64 assembly.
- AArch64 assembly.
- SIMD.
- Register allocation.
- Instruction scheduling.
- Memory-level optimization.
- Multithreading.
- SMT-assisted optimization.
- Formal correctness.
- Performance benchmarking.
- Build reproducibility.
- Security.
- Release acceptance.

## 0.2 Normative terminology

| Term | Meaning |
|---|---|
| MUST | Absolute requirement |
| MUST NOT | Absolute prohibition |
| REQUIRED | Mandatory requirement |
| SHOULD | Strong recommendation; deviation requires justification |
| SHOULD NOT | Strong discouragement; deviation requires justification |
| MAY | Permitted behavior |
| PROHIBITED | Explicitly forbidden behavior |

## 0.3 No conformance tiers

HPCS contains no conformance levels.

There is no H1, H2, H3, basic, intermediate, or advanced compliance.

Every project adopting HPCS MUST satisfy the same applicable requirements.

A requirement may be declared non-applicable only when the component genuinely lacks the relevant behavior.

The reason MUST be documented.

The following are NOT acceptable justifications:

- Implementation difficulty.
- Developer unfamiliarity.
- Time pressure.
- Compiler limitations that can be addressed through an alternative implementation.
- A desire to avoid benchmarking.
- A desire to avoid assembly investigation.
- An assertion that a function is already fast enough without evidence.

## 0.4 Requirement traceability

Every normative requirement MUST have an identifier.

Code reviews, automated diagnostics, verification reports, and design records SHOULD reference relevant requirement identifiers.

## 0.5 Supersession

This document supersedes every previous HPCS-STD-001 version.

All subsequent changes MUST be incorporated into this master document unless an explicitly approved external reference is necessary.

---

# 1. Fundamental Mission

## 1.1 Primary objective

HPCS MUST maximize useful computation completed per unit of time on the target hardware.

The standard treats performance as an integrated property of:

1. The algorithm.
2. The programming language representation.
3. The compiler's intermediate representations.
4. Instruction selection.
5. Register allocation.
6. Instruction scheduling.
7. Instruction delivery.
8. Execution resources.
9. Memory hierarchy.
10. Data representation.
11. SIMD execution.
12. Parallel execution.
13. Synchronization.
14. Binary layout.

A function MUST NOT be considered optimally engineered merely because its C source appears efficient.

A function MUST NOT be considered optimally engineered merely because it uses handwritten assembly.

The actual executed implementation determines performance.

## 1.2 Useful-work principle

The standard optimizes useful work rather than superficial hardware utilization.

An implementation SHOULD maximize:

- Operations completed per second.
- Bytes processed per second.
- Useful instructions retired per cycle.
- Throughput per core.
- Throughput per unit of memory bandwidth.
- Throughput per unit of power where relevant.

A CPU executing useless instructions at full utilization is not considered an optimized system.

## 1.3 Hardware utilization

Every performance-critical component MUST investigate whether available execution resources are underutilized.

This investigation MUST include, where relevant:

- Instruction fetch.
- Instruction decoding.
- Frontend throughput.
- Branch prediction.
- Reorder-buffer occupancy.
- Execution-port utilization.
- Register pressure.
- Load/store throughput.
- Memory-level parallelism.
- Cache behavior.
- Vector-unit utilization.
- Thread availability.

## 1.4 Whole-system optimization

Developers MUST consider the entire execution context.

Optimizing a small arithmetic sequence is insufficient when:

- The surrounding memory access dominates runtime.
- The operation is called through an expensive indirect dispatch.
- The function spills registers at its boundary.
- The algorithm performs unnecessary work.
- Synchronization dominates execution.
- The instruction sequence causes a longer dependency chain.

The complete workload MUST guide optimization.

---

# PART II. COMPILER ARCHITECTURE

# 2. Compiler Ownership and Integration

## 2.1 HPCS compiler requirement

HPCS MUST have a compiler-owned Assembly Optimization Engine, referred to as the AOE.

The AOE MUST be part of the HPCS compiler's machine-code compilation pipeline.

The AOE MUST NOT be implemented merely as:

- An external assembly rewriting script.
- A standalone executable users must manually invoke.
- A post-build disassembly editor.
- A C source transformation script.
- A runtime SMT solver.
- A C constant-expression evaluator.
- A collection of unrelated optimization utilities.

The AOE is an integral compiler subsystem.

## 2.2 Meaning of compiler-integrated solving

SMT solvers operate on the compiler's target-specific assembly representation during the machine-code compilation process.

They do not execute as part of C's `constexpr` evaluation.

They do not execute inside the running application.

They do not require a separate user-facing optimization invocation.

The compiler itself constructs queries, generates candidates, checks equivalence, evaluates modeled costs, and selects verified alternatives.

## 2.3 Compiler implementation strategy

The HPCS optimizing compiler MUST own the AOE.

It MAY be implemented as:

1. A custom compiler.
2. A maintained compiler fork.
3. A maintained LLVM-based compiler with custom machine-code optimization passes.
4. A maintained GCC backend modification.

A Clang frontend combined with a modified LLVM backend is an appropriate implementation strategy.

Stock GCC and stock Clang MUST be retained as comparison compilers.

An unmodified compiler MUST NOT be claimed to execute the HPCS AOE.

## 2.4 Compiler stage integration

The AOE MUST be integrated into the actual machine-code backend.

It MUST support optimization before register allocation and after register allocation.

Where the compiler architecture permits, it SHOULD also operate at instruction-selection boundaries.

The exact implementation MUST preserve the compiler's debug information, control-flow information, relocation information, and ABI requirements.

## 2.5 Compiler stage visibility

The compiler MUST provide internal representations for:

- Frontend source semantics.
- High-level IR.
- Optimized IR.
- Target-specific machine instructions.
- Machine basic blocks.
- Machine functions.
- Virtual registers.
- Physical registers.
- Memory operands.
- Instruction dependencies.
- Register allocation.
- Final emitted instructions.

---

# PART III. C23 LANGUAGE STANDARD

# 3. Canonical C Language Profile

## 3.1 Language baseline

All portable C source MUST conform to C23.

The compiler MUST explicitly select the appropriate C23 language mode.

GNU and Clang extensions MUST be isolated into explicitly identified implementation-specific modules.

Extensions MUST NOT silently leak into the portable core.

## 3.2 C source philosophy

C MUST express the intended computation with explicit types, clear object ownership, valid aliasing contracts, and understandable data dependencies.

The source MUST provide the compiler with accurate information.

The source MUST NOT introduce assumptions that are stronger than the actual program contract.

## 3.3 Explicit function declarations

Every externally visible function MUST have a prior declaration.

All declarations and definitions MUST use complete parameter type information.

Old-style K&R declarations and definitions are prohibited.

The empty parameter-list form MUST NOT be used to ambiguously declare functions.

For a function accepting no parameters, `(void)` MUST be used.

Function declarations MUST accurately communicate constness, ownership, pointer restrictions, and relevant calling conventions where supported.

## 3.4 Header requirements

Every header MUST be independently includable.

Headers MUST declare only their required dependencies.

Headers MUST NOT introduce unexpected mutable objects with external linkage.

Headers MUST NOT contain function implementations that produce duplicate definitions.

Static inline implementations MAY be defined in headers when their semantics and linkage are appropriate.

## 3.5 Include management

Headers MUST use conventional include guards or an explicitly supported equivalent.

Include ordering MUST be deterministic.

Circular include dependencies MUST be eliminated.

## 3.6 Global declarations

Global variables MUST be restricted to deliberately owned module state.

Global mutable variables MUST NOT be used as an informal communication mechanism between unrelated subsystems.

Global mutable state MUST have:

- One declared owner.
- Explicit initialization.
- Defined lifetime.
- Defined synchronization.
- Defined mutation rules.

Global mutable variables MUST NOT be exposed as public writable symbols.

## 3.7 Function boundaries

Functions MUST have clearly defined contracts.

A function MUST document relevant:

- Inputs.
- Outputs.
- Memory effects.
- Ownership.
- Error behavior.
- Concurrency behavior.
- Side effects.
- Alignment.
- Architecture assumptions.

Hot functions SHOULD avoid unnecessary abstraction boundaries that prevent useful optimization.

## 3.8 Expression requirements

Expressions MUST NOT contain uncontrolled side effects.

The result MUST NOT depend on unspecified evaluation order.

Function calls with modifying side effects MUST NOT be embedded in expressions where evaluation order creates ambiguity.

Multiple modifications of the same scalar object within an expression are prohibited unless the sequencing is explicitly defined and reviewed.

## 3.9 Macro requirements

Macros MUST NOT conceal multiple unrelated operations.

Function-like macros MUST NOT evaluate a side-effecting argument more than once.

Function-like macros SHOULD be replaced by static inline functions when equivalent.

Macros MAY remain for:

- Compile-time constants.
- Conditional compilation.
- Assembly templates.
- Architecture selection.
- Compiler attributes.
- Type-independent declarations.
- Generated source interfaces.

## 3.10 Macro bans

The following are prohibited:

- Multi-statement macros without safe single-statement structure.
- Macros that evaluate arguments multiple times.
- Macros with hidden declarations that shadow user variables.
- Macros that silently change control flow.
- Macros that hide memory ownership changes.
- Macros that obscure integer conversions.
- Macros that perform hidden allocations.
- Macros that introduce unobservable compiler assumptions.

---

# 4. Exhaustive C Feature Prohibition Policy

This section establishes the prohibited C language features and extensions.

A prohibited feature MUST NOT be used in production code unless a specific exception is explicitly defined in this standard.

An exception MUST be narrow, documented, and independently reviewed.

## 4.1 Variable-length arrays

**PROHIBITED.**

Variable-length arrays MUST NOT be declared.

This prohibition includes:

- Local variable-length arrays.
- Nested variable-length arrays.
- Variable-length arrays created indirectly through macros.
- Function parameter declarations relying on variable bounds.
- Variable-length stack buffers.

Reasons:

- Unbounded stack consumption.
- Difficult resource analysis.
- Hidden stack allocation.
- Complicated object lifetime.
- Inconsistent implementation support.

Use explicitly bounded arrays, caller-provided buffers, arenas, or dedicated allocation mechanisms.

## 4.2 Dynamic stack allocation

`alloca` and compiler-specific dynamic stack-allocation builtins are prohibited.

Variable-sized stack allocation MUST NOT be introduced through extensions.

Stack allocation MUST have predictable bounds.

## 4.3 `register` storage class

The `register` storage-class specifier is prohibited.

It MUST NOT be used as a mechanism for requesting physical register allocation.

The compiler's register allocator and machine backend control register assignment.

## 4.4 C23 automatic type inference

C23 `auto` type inference MUST NOT be used in production HPCS source.

All variables MUST have explicit declared types.

The intent is to make type width, signedness, representation, and conversion behavior visible during review.

## 4.5 `typeof` and `typeof_unqual`

These facilities MUST NOT be used in handwritten portable code.

They MAY only appear in compiler-generated support code where explicitly required and documented.

Explicit type declarations MUST be preferred.

## 4.6 `_Generic`

`_Generic` MUST NOT be used for hidden type dispatch in application or computational code.

Type-specific functions and explicitly declared interfaces SHOULD be used.

A narrowly scoped compatibility macro MAY be approved for a public C API, but the macro MUST NOT introduce hidden evaluation, conversions, or control flow.

## 4.7 Bitfields

C bitfields are prohibited.

This includes:

- Signed bitfields.
- Unsigned bitfields.
- Implementation-dependent packed bitfields.
- Bitfield-based hardware register definitions.
- Bitfield-based network or file formats.
- Bitfield-based synchronization state.

Bit ordering, allocation unit layout, and access behavior can depend on the implementation.

Use explicit integer types and masks.

## 4.8 Flexible array members

Flexible array members are prohibited in the HPCS portable data model.

Use:

- Separate buffers.
- Explicit slice structures.
- Arena allocations.
- Explicitly bounded arrays.

This ensures the data contract remains independent of implicit trailing-storage assumptions.

## 4.9 Zero-length array extensions

Zero-length arrays and single-element trailing-array allocation hacks are prohibited.

## 4.10 Anonymous structures and unions

Anonymous structures and unions are prohibited in the portable source profile.

All nested representations MUST have named types and documented ownership.

## 4.11 Union type punning

Unverified union type punning is prohibited.

A tagged union MAY be used for legitimate sum-type representation, provided:

- The active member is tracked.
- All reads access the active member or use a specifically permitted representation mechanism.
- Object lifetime and initialization are valid.
- The representation is not assumed portable across ABIs.

## 4.12 Packed structures

Packed C structures are prohibited for ordinary in-memory data structures.

Compiler attributes that force packed layout MUST NOT be used as a substitute for explicit serialization.

Packed structures MAY only be considered inside an isolated format-conversion module when an external binary format requires an exact representation and all alignment hazards are handled.

The portable API MUST not expose the packed layout directly.

## 4.13 Unnamed bitfield padding

Unnamed bitfields MUST NOT be used as a portable layout-control mechanism.

## 4.14 Computed goto

GNU labels-as-values and computed goto are prohibited.

Structured control flow MUST be used.

## 4.15 Nested functions

Nested function extensions are prohibited.

## 4.16 Statement expressions

GNU statement expressions are prohibited in normal C source.

## 4.17 Old-style function definitions

Old-style C function definitions are prohibited.

All functions MUST have explicit prototypes.

## 4.18 Implicit function declarations

Implicit function declarations are prohibited.

The build MUST treat any occurrence as an error.

## 4.19 Non-prototype declarations

Declarations lacking an explicit parameter type list MUST NOT be used.

## 4.20 Direct and indirect recursion

Recursive function execution is prohibited in production code.

This includes:

- Direct recursion.
- Mutual recursion.
- Recursion hidden behind function pointers.
- Recursive callback chains.
- Unbounded recursive descent.

Algorithms MUST use explicit state machines, stacks, queues, worklists, or iterative transformations.

This rule is intended to make control flow, stack consumption, and worst-case behavior explicitly analyzable.

## 4.21 Nonlocal control transfer

The following are prohibited in normal application and library code:

- `setjmp`.
- `longjmp`.
- `sigsetjmp`.
- `siglongjmp`.

Nonlocal jumps MUST NOT be used to avoid normal resource management or error propagation.

## 4.22 Variadic functions

New variadic functions are prohibited in the computational core.

Unrestricted `...` APIs MUST NOT be introduced for ordinary application interfaces.

A dedicated diagnostic formatting adapter MAY use an existing variadic interface at the application boundary.

The adapter MUST NOT be used in hot paths.

## 4.23 Function pointer conversions

The following are prohibited:

- Object-pointer to function-pointer conversions.
- Function-pointer to object-pointer conversions.
- Integer-to-function-pointer reconstruction.
- Function-pointer reinterpretation through incompatible function types.

A function pointer MUST only be invoked through a compatible function type.

## 4.24 Mutable static locals

Mutable function-local static objects are prohibited in ordinary application modules.

Persistent state MUST be stored in an explicitly owned object or module.

Any required once-only initialization MUST use an explicit initialization mechanism.

## 4.25 Uncontrolled storage-duration assumptions

Objects MUST NOT be accessed beyond their declared lifetime.

Compound literals MUST NOT be used to disguise temporary object ownership or lifetime requirements.

Compound literals MAY be used for fixed, valid initializer construction where their lifetime is unambiguous.

## 4.26 `volatile`

`volatile` is prohibited as a general-purpose optimization, concurrency, or memory-ordering mechanism.

It MUST NOT be used for:

- Thread synchronization.
- Preventing compiler optimization indiscriminately.
- Creating fake memory dependencies.
- Replacing atomics.
- Replacing compiler barriers.
- Replacing processor fences.
- Forcing repeated memory loads without a defined hardware-access contract.

Permitted uses are restricted to legitimate memory-mapped I/O and explicitly documented platform interfaces.

## 4.27 Type-punning pointer casts

Arbitrary incompatible-pointer casts are prohibited.

Character-type access to object representations and properly specified `memcpy` operations remain permitted.

## 4.28 Pointer-to-integer reconstruction

Converting arbitrary integer values into dereferenceable pointers is prohibited outside documented platform-specific interfaces.

Pointer-to-integer conversion MUST NOT be treated as a universally portable object identity mechanism.

## 4.29 Implicit narrowing

Implicit conversions that may lose information are prohibited in performance-critical arithmetic.

All narrowing operations MUST be explicit.

The implementation MUST prove that the value is representable or explicitly define the intended truncation behavior.

## 4.30 Uncontrolled enumeration representations

Enumerations MUST NOT be used as externally visible binary representations unless the underlying representation is explicitly controlled by the ABI.

Numeric serialization MUST use explicitly sized integer types.

## 4.31 Uncontrolled character representation

Plain `char` MUST NOT be used for numeric byte processing.

Use `uint8_t`, where available and appropriate, or `unsigned char`.

Plain `char` MAY be used for text under an explicitly defined encoding contract.

## 4.32 Unspecified object representation

Padding bytes MUST NOT be treated as meaningful application data.

Structures MUST NOT be compared with `memcmp` as a logical equality operation when padding or representation differences may exist.

## 4.33 Nonportable layout assumptions

The following are prohibited without an explicit platform contract:

- Assuming integer endianness.
- Assuming structure padding.
- Assuming enum width.
- Assuming pointer representation.
- Assuming atomic representation.
- Assuming `long` has a particular width.
- Assuming `long double` has a particular format.
- Assuming all-zero bytes represent every possible null pointer.
- Assuming all-zero bytes represent every valid floating-point or pointer representation.

---

# 5. Restricted C Features

The following are not universally prohibited, but their use MUST be controlled.

## 5.1 `_BitInt`

C23 bit-precise integers MAY be used for specialized arithmetic.

Their width MUST be explicitly declared.

The compiler MUST provide a correct implementation.

Their ABI representation MUST NOT be assumed portable unless explicitly specified.

They MUST be benchmarked against standard fixed-width integer alternatives where performance matters.

## 5.2 Complex arithmetic

Complex-number types MAY be used in numerical modules.

They SHOULD NOT be introduced in unrelated systems or computational kernels without a mathematical requirement.

## 5.3 `long double`

`long double` MUST NOT be used casually in portable performance-critical code.

Its representation and performance vary between platforms.

It MAY be used where a numerical contract specifically requires its precision or range.

## 5.4 Floating-point environment

Dynamic rounding-mode manipulation and floating-point exception-state dependence MUST be documented.

Functions modifying the floating-point environment MUST NOT be silently called from arbitrary hot paths.

## 5.5 `goto`

Arbitrary goto-based control flow is prohibited.

A single forward-only cleanup transfer MAY be used where multiple resource acquisitions make structured cleanup substantially less reliable.

The permitted cleanup jump MUST:

- Target one dedicated cleanup block.
- Move forward in source control flow.
- Not enter another object's scope improperly.
- Not cross invalid initialization boundaries.
- Not create a hidden loop.
- Not replace ordinary structured control flow.

Backward goto-based loops are prohibited.

## 5.6 Function pointers

Indirect function calls MUST NOT appear in innermost computational loops unless their use is justified by a measured architecture or algorithmic requirement.

Runtime dispatch SHOULD select a direct function implementation before entering repeated computation.

## 5.7 Atomic operations

C atomics are permitted and SHOULD be used for ordinary C concurrency.

Their memory ordering MUST be justified.

The lock-free properties of hot-path atomic types MUST be verified on the target.

## 5.8 Thread-local storage

Thread-local variables MAY be used.

Their access cost MUST be measured where they occur in hot paths.

They MUST NOT be used to hide ownership or lifetime problems.

## 5.9 Standard library

The standard library MAY be used where it provides correct and suitable functionality.

Every library call in an identified hot kernel MUST be evaluated for generated code, call overhead, allocation, synchronization, and memory effects.

A library implementation MUST NOT be assumed faster or slower without evidence.

---

# PART IV. PROHIBITED CODING PRACTICES

# 6. Global Banned-Practice Register

This section is mandatory.

The practices below MUST be actively eliminated during implementation, review, and refactoring.

## 6.1 Ambiguous arithmetic

Prohibited practices:

- Mixing signed and unsigned arithmetic without an explicit mathematical contract.
- Performing arithmetic in an unintended promoted width.
- Relying on signed overflow.
- Performing unverified narrowing.
- Shifting by invalid counts.
- Using negative values as unsigned lengths.
- Ignoring multiplication overflow in allocation calculations.
- Assuming division cannot fail.
- Using a type wider than necessary without a reason.
- Using a type too narrow to represent intermediate results.

Every arithmetic expression in critical code MUST have an understood range.

## 6.2 Unverified casts

The following are prohibited:

- Casts added solely to silence warnings.
- Casts that conceal narrowing.
- Pointer casts that violate alignment.
- Pointer casts that violate aliasing.
- Function-pointer reinterpretation.
- Integer-to-pointer reconstruction without a platform contract.
- Casting away `const`.
- Casting away `volatile`.
- Casting away alignment requirements.

Every nontrivial cast MUST have an explicit semantic justification.

## 6.3 Hidden memory ownership

Prohibited practices:

- Functions silently taking ownership of caller memory.
- Functions silently freeing caller-owned memory.
- Returning pointers to expired stack objects.
- Returning pointers into temporary buffers.
- Sharing mutable storage without a concurrency contract.
- Retaining pointers beyond documented object lifetimes.
- Using global buffers as undocumented shared scratch storage.

Every pointer-bearing interface MUST define ownership and lifetime.

## 6.4 Unchecked allocation

The following are prohibited:

- Ignoring allocation failure.
- Multiplying allocation counts without overflow checks.
- Assuming an allocation is suitably aligned without proof.
- Assuming a zero-size allocation behaves like a normal allocation.
- Reallocating memory while aliases to the old allocation remain in use.
- Keeping pointers into an allocation across a successful reallocation.
- Allocating unbounded amounts of memory based on untrusted input.

Allocation sizes MUST be computed safely.

## 6.5 Incorrect zero initialization

`memset(object, 0, sizeof object)` MUST NOT be used as a universal object initializer when the object contains types whose all-bits-zero representation is not guaranteed to be the required semantic zero representation.

This includes potentially:

- Pointer members.
- Floating-point members.
- Implementation-dependent types.

Use correct language initialization or typed initialization helpers.

## 6.6 Incorrect memory operations

The following are prohibited:

- Overlapping `memcpy`.
- Reading uninitialized padding.
- Writing beyond destination objects.
- Copying objects with invalid active-member state.
- Performing unaligned typed access without valid guarantees.
- Assuming `memset` clears security secrets in an optimization-resistant manner.
- Using `memcmp` as semantic structure equality.
- Using `strncpy` as a general safe replacement for `strcpy`.

## 6.7 Hidden state

The following are prohibited:

- Mutable global state used as a shortcut.
- Mutable static locals used to avoid passing context.
- Unspecified singleton ownership.
- Hidden lazy initialization in frequently called functions.
- Uncontrolled shared scratch buffers.
- Hidden thread-local caches.
- APIs whose behavior changes based on undocumented prior calls.

## 6.8 Control-flow practices

The following are prohibited:

- Unbounded recursion.
- Computed goto.
- Backward goto loops.
- Nonlocal jumps.
- Hidden function calls inside expressions with side effects.
- Dependence on unspecified evaluation order.
- Unreachable-code assumptions without proof.
- Uncontrolled fallthrough.
- Switch statements with undocumented fallthrough.
- Accidental empty loop bodies.
- Loops whose termination depends on signed overflow.

## 6.9 Loop practices

The following are prohibited in hot kernels unless explicitly justified:

- Recomputing loop-invariant expressions.
- Repeatedly calculating constant bounds.
- Performing unnecessary division inside loops.
- Performing redundant address calculations.
- Using an unnecessarily expensive induction variable.
- Creating dependency chains from avoidable accumulator reuse.
- Copying entire large structures each iteration.
- Calling general-purpose callbacks for trivial inner-loop operations.
- Performing unpredictable allocations within iterations.
- Excessively unrolling without measuring register pressure.
- Using arbitrary prefetch distances.
- Using vector masks that discard most useful lanes without investigation.
- Processing tails through an unnecessarily expensive generic fallback.

## 6.10 Branch practices

The following are prohibited:

- Manual branch-prediction hints without representative profiling evidence.
- Assuming branchless code is automatically faster.
- Assuming conditional moves are automatically faster.
- Excessive unpredictable indirect calls.
- Duplicating large code regions without code-size analysis.
- Artificial branches inserted merely to control perceived execution behavior.

Branch optimization MUST use the actual input distribution.

## 6.11 Memory-layout practices

The following are prohibited:

- Blind cache-line padding.
- Blind packing.
- Blind structure splitting.
- Unnecessary pointer chasing.
- Unnecessary linked-list traversal in dense numerical data.
- Repeated allocation of tiny related objects without justification.
- Uncontrolled memory fragmentation.
- False cache-line sharing.
- Unverified prefetching.
- Unnecessary cross-NUMA memory access.

## 6.12 Threading practices

The following are prohibited:

- Data races.
- Volatile-based synchronization.
- Unnecessary sequentially consistent atomics.
- Unbounded busy waiting.
- Locks inside trivially local operations without justification.
- Spinlocks without progress analysis.
- False sharing left uninvestigated.
- Unbounded lock acquisition chains.
- Lock-order cycles without a defined prevention mechanism.
- Thread creation in computational inner loops.
- Uncontrolled work-queue growth.
- Shared global scratch buffers without synchronization.

## 6.13 Error-handling practices

The following are prohibited:

- Silently ignored error codes.
- Hidden error state.
- Unchecked error propagation.
- Undefined output state on failure.
- Returning success after partial failure without a documented contract.
- Using assertions as the sole runtime input validation mechanism.
- Releasing resources incorrectly on exceptional paths.

## 6.14 API practices

The following are prohibited:

- Unclear ownership.
- Unclear buffer capacities.
- Untyped error conventions.
- Undocumented aliasing.
- Unspecified alignment.
- Exposing architecture-specific internal representation unintentionally.
- Callback interfaces in inner loops without justification.
- APIs that require excessive structure copying.

## 6.15 Macro practices

Macros MUST NOT:

- Evaluate side-effecting arguments more than once.
- Hide allocation.
- Hide deallocation.
- Introduce hidden locks.
- Hide pointer arithmetic.
- Hide narrowing conversions.
- Change return behavior.
- Introduce hidden labels.
- Redefine standard library identifiers.
- Silently change platform behavior.

## 6.16 Compiler-assumption practices

The following are prohibited:

- False `__builtin_assume` assumptions.
- False `__builtin_unreachable` assumptions.
- False alignment assumptions.
- False non-null assumptions.
- False object-size assumptions.
- False aliasing assertions.
- Fake branch probabilities.
- Unverified vectorization promises.
- Unverified loop-independence declarations.
- Unverified `ivdep` use.

Every optimization hint MUST be supported by a real invariant.

## 6.17 Assembly practices

The following are prohibited:

- Undeclared register modifications.
- Undeclared flag modifications.
- Hidden memory effects.
- Incorrect input-only operand modification.
- Incorrect early-clobber use.
- Incorrect register overlap assumptions.
- Incorrect stack manipulation.
- Hidden function calls.
- Opaque modifications to compiler-visible state.
- Unverified use of condition flags.
- Unnecessary `"memory"` clobbers.
- `asm volatile` used merely to prevent optimization.
- Hardware fences without an ordering or security requirement.
- Unsupported instruction execution.
- Incorrect ABI preservation.
- Assembly that assumes incidental register assignment.
- Assembly that relies on undocumented instruction behavior.

## 6.18 Benchmarking practices

The following are prohibited:

- Comparing different semantics.
- Excluding overhead from only one candidate.
- Using unrepresentative input distributions without disclosure.
- Reporting peak performance as steady-state performance.
- Reporting CPU utilization as proof of speed.
- Hiding regressions.
- Accepting measurement noise as a speedup.
- Benchmarking while thermal conditions differ materially without disclosure.
- Comparing unrelated processor states.
- Retaining only successful benchmark runs.

## 6.19 Build practices

The following are prohibited:

- Silently disabling required warnings.
- Disabling strict aliasing to accommodate invalid code.
- Enabling fast-math globally without a relaxed numerical contract.
- Using undefined-behavior assumptions to justify incorrect code.
- Using undocumented compiler flags.
- Silently downgrading diagnostics.
- Using unverified target architecture flags.
- Shipping unsupported ISA instructions in a baseline binary.
- Using `-march=native` as the undisclosed requirement of a supposedly portable release binary.

---

# PART V. STANDARD LIBRARY RESTRICTIONS

# 7. Banned and Restricted Library Interfaces

## 7.1 Unsafe string operations

The following functions MUST NOT be used in HPCS application code:

- `gets`.
- `strcpy`.
- `strcat`.
- `sprintf`.
- `vsprintf`.

The following MUST NOT be used as assumed-safe replacements:

- `strncpy`.
- `strncat`.

These functions do not establish complete destination-size and termination safety contracts automatically.

Use explicit bounded interfaces or custom validated operations.

## 7.2 Unsafe parsing

The following MUST NOT be used for strict input parsing:

- `atoi`.
- `atol`.
- `atoll`.
- `atof`.

Use checked conversion functions or a project-defined parser with explicit overflow, syntax, and boundary handling.

## 7.3 Hidden-state tokenization

`strtok` is prohibited.

Its hidden state and non-reentrant behavior are unacceptable for the standard parsing interface.

Use an explicit parser state.

## 7.4 General formatted I/O

The following are prohibited in computational hot paths:

- `printf`.
- `fprintf`.
- `sprintf`.
- `snprintf`.
- `vprintf`.
- `vsnprintf`.
- General-purpose formatted scanning.

Diagnostics MUST be isolated from computational kernels.

## 7.5 General-purpose sorting and searching

`qsort` and `bsearch` MUST NOT be used inside designated hot kernels without a documented performance comparison.

Specialized implementations SHOULD be preferred where comparator overhead, indirection, or data layout materially affects performance.

## 7.6 Random number generation

The standard `rand` interface MUST NOT be used in performance-critical or concurrent random-number generation.

A project MUST use an explicitly specified generator appropriate to its statistical, performance, and security requirements.

## 7.7 Locale-dependent behavior

Locale-dependent formatting and parsing MUST NOT occur inside computational kernels.

Locale initialization SHOULD be isolated to startup or user-facing boundaries.

## 7.8 Global error state

`errno` MUST NOT be used as an implicit communication channel inside hot kernels.

Error values SHOULD be returned explicitly.

## 7.9 Allocation interfaces

Direct use of `malloc`, `calloc`, `realloc`, and `free` MUST be isolated to the designated memory-management subsystem.

Application modules MUST use the project memory API.

Every allocation MUST have a defined capacity, alignment, owner, and release contract.

## 7.10 Standard library benchmarking

A standard library function MAY be used where it is the best implementation.

Its generated code, hidden behavior, allocation, synchronization, and performance MUST be understood.

---

# PART VI. DIAGNOSTICS AND BUILD DISCIPLINE

# 8. Compiler Diagnostic Requirements

## 8.1 Mandatory diagnostic profile

The GCC build SHOULD enable, as applicable:

- `-Wall`.
- `-Wextra`.
- `-Wpedantic`.
- `-Wconversion`.
- `-Wsign-conversion`.
- `-Wshadow`.
- `-Wstrict-prototypes`.
- `-Wmissing-prototypes`.
- `-Wold-style-definition`.
- `-Wcast-align`.
- `-Wcast-qual`.
- `-Wformat=2`.
- `-Wundef`.
- `-Wvla`.
- `-Walloca`.
- `-Wstrict-aliasing`.
- `-Warray-bounds`.
- `-Wuninitialized`.
- `-Wmaybe-uninitialized`.
- `-Wrestrict`.
- `-Wreturn-type`.
- `-Wsequence-point`.
- `-Werror`.

Equivalent Clang diagnostics MUST be enabled where available.

Compiler-version differences MUST be recorded.

## 8.2 Warning policy

Warnings MUST NOT be casually suppressed.

A suppression MUST identify:

- The exact diagnostic.
- The affected line or region.
- The technical reason.
- The proof that the code remains correct.
- The responsible reviewer.

Project-wide blanket warning suppression is prohibited.

## 8.3 Static analysis

Static analysis MUST be integrated into the normal development process.

Applicable tools MAY include compiler analyzers, Clang Static Analyzer, GCC analyzer, and additional data-flow or memory-analysis tools.

## 8.4 Sanitizers

Applicable correctness builds MUST be tested with:

- AddressSanitizer.
- UndefinedBehaviorSanitizer.
- ThreadSanitizer.
- MemorySanitizer where supported.

Instrumentation MUST be separated from performance measurements.

---

# PART VII. MEMORY AND DATA ENGINEERING

# 9. Memory Architecture

## 9.1 Allocation discipline

Hot paths MUST NOT perform uncontrolled allocation.

The memory subsystem MUST expose:

- Allocation.
- Deallocation.
- Reallocation where required.
- Alignment.
- Capacity.
- Ownership.
- Exhaustion behavior.
- Concurrency behavior.

## 9.2 Preallocation

Steady-state workloads SHOULD preallocate required memory.

The capacity MUST be based on a documented workload or explicit growth policy.

## 9.3 Arena allocation

Arenas MAY be used for bounded-lifetime objects.

Arena reset MUST NOT occur while objects remain in use.

## 9.4 Per-thread allocation

Thread-local allocation contexts MAY be used to reduce contention.

They MUST have defined ownership and cleanup.

## 9.5 Cache architecture

Every important structure MUST be evaluated for cache behavior.

The implementation MUST consider:

- L1 data locality.
- L2 locality.
- Last-level cache.
- Cache-line transfers.
- Write allocation.
- Store forwarding.
- Cache pollution.
- TLB reach.
- NUMA locality.

## 9.6 Data-layout alternatives

Performance-critical structures MUST evaluate relevant layouts:

- AoS.
- SoA.
- AoSoA.
- Blocked arrays.
- Packed representations where valid.
- Separate hot/cold data.
- Index-based structures.

## 9.7 Prefetch

Software prefetching MUST be measured.

The optimizer MUST consider:

- Access distance.
- Memory latency.
- Outstanding requests.
- Cache level.
- Cache pollution.
- Hardware prefetch behavior.

## 9.8 Streaming

Non-temporal operations MAY be used where their behavior matches the workload.

They MUST NOT be used blindly for data that will immediately be reused.

## 9.9 Memory-level parallelism

Memory-intensive kernels MUST investigate independent memory requests.

Unnecessary dependency chains MUST be removed where possible.

## 9.10 Alignment

Alignment requirements MUST be proven at allocation and access boundaries.

Unaligned access MUST be evaluated on the specific target processor.

---

# PART VIII. ASSEMBLY ENGINEERING

# 10. GNU Extended Inline Assembly

## 10.1 First-class implementation status

GNU extended inline assembly is an unrestricted implementation option within its declared compiler contract.

It MAY be used to implement any operation whose machine effects can be accurately expressed.

## 10.2 Required operand declaration

Each inline assembly block MUST accurately specify:

- Inputs.
- Outputs.
- Read/write operands.
- Tied operands.
- Early-clobber outputs.
- Register constraints.
- Immediate constraints.
- Memory constraints.
- Register clobbers.
- Condition-code clobbers.
- Memory clobbers where necessary.

## 10.3 Input operands

Input-only operands MUST NOT be modified.

Modified values MUST be represented as outputs or read/write operands.

The compiler MUST NOT be expected to discover hidden input mutations.

## 10.4 Register constraints

Register constraints MUST accurately describe the permitted machine registers.

The assembly MUST NOT depend on an incidental register selected in one compiler version.

## 10.5 Early-clobber

Early-clobber constraints MUST be used where an output is modified before all relevant input values are consumed.

## 10.6 Clobbers

Every modified register that is not represented as an output MUST be declared appropriately.

Condition-code effects MUST be represented.

## 10.7 Memory effects

Precise memory operands SHOULD be used whenever possible.

A `"memory"` clobber MUST be used when assembly accesses otherwise unrepresented memory.

A blanket `"memory"` clobber SHOULD NOT be added merely for convenience because it can unnecessarily restrict compiler memory optimization.

## 10.8 Compiler memory barriers

Compiler memory barriers MUST be distinguished from hardware fences.

A compiler memory barrier does not prevent the processor from speculating memory operations.

## 10.9 Hardware fences

Hardware fences MUST have a documented architectural purpose.

## 10.10 Volatile assembly

`asm volatile` MUST only be used where its side-effect or ordering semantics justify it.

It MUST NOT be used as a substitute for correct operand declarations.

## 10.11 Stack

Ordinary extended assembly MUST preserve the stack pointer as required by the compiler.

The stack pointer MUST NOT be used as a general clobber declaration.

Untracked push/pop sequences are prohibited inside ordinary inline assembly.

## 10.12 Calls

Hidden calls are prohibited.

Assembly calls requiring a complete machine-state contract SHOULD be implemented as standalone assembly routines.

## 10.13 Assembly control flow

`asm goto` MUST be used only where control-flow edges are completely represented.

Ordinary hidden branches out of inline assembly are prohibited.

## 10.14 Required review

Every nontrivial assembly block MUST undergo:

- Operand review.
- Register review.
- Clobber review.
- Stack review.
- Disassembly inspection.
- Correctness testing.
- Compiler compatibility testing.

---

# 11. Standalone Assembly

## 11.1 General authority

Standalone assembly MAY implement complete performance-critical routines.

No arbitrary function-size or assembly-percentage restriction exists.

## 11.2 Assembly interface

Every assembly routine MUST document:

- Symbol name.
- ABI.
- Architecture.
- ISA.
- Input arguments.
- Output values.
- Register inputs.
- Register outputs.
- Preserved registers.
- Clobbered registers.
- Modified flags.
- Memory effects.
- Stack effects.
- Alignment.
- Unwind behavior.
- Security properties.

## 11.3 Register preservation

Every required callee-preserved register MUST be preserved.

Every caller-saved register MUST be treated according to the ABI.

## 11.4 Stack

Stack alignment MUST be maintained.

Red-zone and shadow-space rules MUST be respected.

## 11.5 Unwinding

Assembly participating in stack unwinding MUST provide valid unwind metadata.

## 11.6 Position independence

Addressing, relocations, and symbol references MUST comply with the target object format.

## 11.7 Security

Assembly MUST comply with enabled CET, BTI, shadow-stack, pointer-authentication, and other platform protections.

## 11.8 Full-kernel implementation

Hot computational kernels SHOULD be implemented as integrated assembly routines when doing so exposes better register allocation and instruction scheduling.

Isolated instruction substitutions are insufficient when the surrounding loop offers greater optimization opportunities.

---

# PART IX. COMPILER-INTEGRATED ASSEMBLY OPTIMIZATION ENGINE

# 12. Machine Assembly Intermediate Representation

## 12.1 Mandatory representation

The AOE MUST operate on a structured Machine Assembly Intermediate Representation (MAIR).

MAIR MUST contain actual target-specific machine instruction objects.

It MUST NOT rely solely on textual assembly string manipulation.

## 12.2 Instruction representation

Each machine instruction MUST represent:

- Opcode.
- Encoding constraints.
- Operand types.
- Operand widths.
- Register uses.
- Register definitions.
- Immediate values.
- Memory operands.
- Addressing modes.
- Condition-code effects.
- Control-flow effects.
- Instruction-set requirements.
- Relevant exceptions.
- Machine-state effects.

## 12.3 Register representation

MAIR MUST distinguish:

- Virtual registers.
- Physical registers.
- Register classes.
- Register subregisters.
- Register aliases.
- Fixed-register constraints.
- Live ranges.
- Register masks.
- Clobbers.

## 12.4 Memory representation

MAIR MUST represent:

- Memory locations.
- Access widths.
- Loads.
- Stores.
- Read/write effects.
- Alignment.
- Volatility.
- Atomicity.
- Ordering.
- Aliasing information.

## 12.5 Flag representation

The representation MUST explicitly track condition-code definitions and uses.

x86 RFLAGS and AArch64 NZCV MUST have accurate architecture-specific models.

## 12.6 Architecture semantics

Every instruction in the solver's candidate grammar MUST have a machine-semantic model.

An instruction MUST NOT be used in synthesis merely because its assembler mnemonic is known.

---

# 13. Compiler Integration and Pass Ordering

## 13.1 Mandatory invocation

Every generated function MUST pass through mandatory deterministic machine-level optimization.

Every eligible straight-line machine region MUST be considered by the AOE.

Every identified hot region MUST receive deeper assembly search.

## 13.2 Pre-register-allocation phase

The AOE MUST operate before physical register allocation.

It MUST investigate:

- Instruction selection improvements.
- Arithmetic rewriting.
- Redundant operations.
- Constant folding.
- Dependency elimination.
- Addressing-mode selection.
- Register-class selection.
- Instruction fusion.
- Vector instruction alternatives.

## 13.3 Register allocation phase

The compiler MUST perform register allocation based on the optimized machine representation.

## 13.4 Post-register-allocation phase

The AOE MUST operate again after physical register allocation.

It MUST investigate:

- Redundant physical register moves.
- Spills.
- Reloads.
- Physical register reuse.
- Register copy propagation.
- Stack memory traffic.
- Post-allocation instruction combining.
- Physical-register scheduling.
- Dead physical definitions.

## 13.5 Final scheduling phase

Final instruction scheduling MUST account for the actual allocated register state.

## 13.6 Final validation

Before code emission, the compiler MUST verify:

- Register legality.
- Instruction legality.
- ABI constraints.
- Stack correctness.
- Control-flow integrity.
- Memory effects.
- Relocation validity.
- Required architectural features.

## 13.7 No bypass

Generated machine functions MUST NOT silently bypass the AOE.

A function that contains an unsupported instruction or representation MAY retain an unmodified region, but that region MUST be explicitly identified and reported.

---

# PART X. SMT AND MACHINE-CODE SUPEROPTIMIZATION

# 14. Solver Integration

## 14.1 Solver location

SMT solvers MUST be integrated inside the AOE.

They operate during the compiler's backend assembly optimization phase.

They do not operate on C `constexpr` expressions.

They do not run in the application.

They do not require a separate user script.

## 14.2 Solver selection

| Solver | Responsibility |
|---|---|
| Z3 | Primary instruction synthesis, bit-vector reasoning, and constraints |
| Bitwuzla | Independent bit-vector verification and applicable floating-point reasoning |
| cvc5 | Independent verification and additional theory support |

## 14.3 API integration

The compiler SHOULD use the supported in-process APIs of the selected solvers.

The compiler MUST NOT spawn external solver executables for normal AOE operation.

## 14.4 Query construction

The compiler MUST construct queries from the MAIR representation.

It MUST NOT reconstruct source-level C expressions and pretend to be optimizing machine assembly.

## 14.5 Equivalence

For original sequence \(O\) and candidate sequence \(C\), the compiler MUST establish equivalence for the declared input and machine-state contract.

A useful formulation is:

\[
\exists S:\operatorname{Obs}(O,S)\ne\operatorname{Obs}(C,S)
\]

Where \(S\) represents the applicable initial machine state and \(\operatorname{Obs}\) represents all relevant observable outputs and state changes.

An unsatisfiable inequivalence query establishes equivalence under the model and assumptions.

A satisfiable query produces a counterexample.

## 14.6 CEGIS

The AOE SHOULD use Counterexample-Guided Inductive Synthesis where appropriate.

The system SHOULD:

1. Generate a candidate.
2. Check equivalence.
3. Retain a counterexample on failure.
4. Refine the candidate constraints.
5. Generate another candidate.
6. Repeat until success, exhaustion, or termination.

## 14.7 Bounded search

Candidate generation MUST be bounded to maintain compiler reliability.

The AOE MUST retain a known valid incumbent.

Exhausting a search budget MUST NOT cause compilation to use an unverified result.

## 14.8 Independent solver verification

Important transformations SHOULD be checked using an independent solver.

A disagreement MUST trigger investigation.

`unknown`, timeout, crash, incomplete model, or invalid encoding MUST NOT count as a proof.

## 14.9 Solver cost

Solver execution cost MUST be measured independently from generated-program performance.

The compiler SHOULD cache reusable semantic results.

The cache key MUST identify:

- Original machine region.
- Target ISA.
- Target cost model.
- Solver version.
- Semantic-model version.
- AOE pass version.
- Relevant constraints.

An invalid or stale proof MUST NOT be reused.

## 14.10 Determinism

The AOE SHOULD produce reproducible results for identical inputs and configuration.

Solver random seeds and heuristic settings MUST be recorded where relevant.

---

# 15. Assembly Candidate Generation

## 15.1 Required synthesis operations

The AOE MUST generate candidates through:

- Instruction substitution.
- Instruction reordering.
- Arithmetic rewriting.
- Logical rewriting.
- Register reassignment.
- Addressing-mode folding.
- Instruction combining.
- Redundant operation removal.
- Dependency reduction.
- Conditional instruction substitution.
- Branch transformations.
- SIMD substitutions.
- Memory-operation transformations where proven safe.

## 15.2 Candidate scope

The AOE MUST support:

- Single instructions.
- Multi-instruction regions.
- Register-only basic blocks.
- Multi-basic-block regions.
- Memory-operation regions.
- Hot traces.
- Loop bodies.
- SIMD regions.

## 15.3 Arithmetic optimization

The AOE MUST consider:

- Addition/subtraction transformations.
- Multiplication alternatives.
- Division alternatives where exact.
- Modulo transformations.
- Constant multiplication.
- Shift and rotate sequences.
- Carry-chain operations.
- Bit extraction.
- Bit insertion.
- Population counting.
- Leading/trailing-zero counting.
- Address arithmetic.
- Fused operations.

## 15.4 Branch optimization

The AOE MUST investigate:

- Branch-to-select transformations.
- Conditional moves.
- Conditional set operations.
- Predicate operations.
- Mask operations.
- Branch elimination.
- Branch restructuring.
- Fall-through layout.

A branchless alternative MUST NOT automatically win.

## 15.5 Memory optimization

The AOE MUST investigate:

- Redundant loads.
- Redundant stores.
- Load combining.
- Store combining.
- Address calculation reuse.
- Memory dependency reduction.
- Load/store scheduling.
- Vector memory operations.
- Safe prefetching alternatives.

## 15.6 Flags

Flag dependencies MUST be modeled explicitly.

The AOE MUST identify whether condition-code definitions are live.

It MAY eliminate flag-producing work when the flags are genuinely unobservable.

It MUST preserve every live flag result.

## 15.7 Instruction fusion

The AOE SHOULD consider instruction fusion and combined operand forms where supported.

## 15.8 Multi-accumulator transformations

Independent accumulators SHOULD be considered for suitable reduction kernels.

The transformation MUST preserve the arithmetic contract, including exact integer or floating-point semantics.

## 15.9 Instruction count

Instruction count MAY be used as one objective.

It MUST NOT be used as the sole objective.

---

# PART XI. HARDWARE COST MODEL

# 16. Microarchitecture-Specific Cost Modeling

## 16.1 Separate models

The compiler MUST maintain separate x86-64 and AArch64 cost models.

## 16.2 Microarchitecture profiles

Where target processors materially differ, the compiler SHOULD maintain separate profiles.

Each profile SHOULD contain:

- Instruction latency.
- Reciprocal throughput.
- Execution-resource usage.
- Register constraints.
- Load/store throughput.
- Branch costs.
- Vector costs.
- Relevant frequency effects.
- Instruction-size information.

## 16.3 Multiple objectives

The compiler MUST consider:

1. Semantic equivalence.
2. Architectural legality.
3. ABI compliance.
4. Register pressure.
5. Critical-path latency.
6. Reciprocal throughput.
7. Memory traffic.
8. Branch behavior.
9. Code size.

## 16.4 Pareto candidates

The AOE SHOULD retain nondominated candidates across the relevant performance dimensions.

A latency-oriented candidate and a throughput-oriented candidate MAY both be retained.

## 16.5 Model uncertainty

Static cost predictions MUST be identified as estimates.

Actual processor benchmarking determines final performance acceptance.

---

# PART XII. REGISTER ALLOCATION AND INSTRUCTION SCHEDULING

# 17. Advanced Register Engineering

## 17.1 Mandatory allocator

The HPCS optimizing compiler MUST include a register allocator that understands architecture-specific constraints.

## 17.2 Allocation requirements

The allocator MUST consider:

- Live ranges.
- Register classes.
- Fixed-register operands.
- Caller/callee preservation.
- Call-crossing values.
- Vector registers.
- Predicate registers.
- Register aliases.
- Subregisters.
- Spill costs.
- Rematerialization.

## 17.3 Allocation algorithms

The compiler SHOULD implement and compare:

- Graph coloring.
- Iterated register coalescing.
- Linear scan.
- Live-range splitting.
- Priority-based allocation.
- Architecture-specific allocation heuristics.

## 17.4 Register coalescing

Redundant register copies SHOULD be removed where legal.

Coalescing MUST NOT create unacceptable register pressure.

## 17.5 Spill prevention

The allocator MUST identify avoidable spills.

It SHOULD use:

- Live-range splitting.
- Rematerialization.
- Register reuse.
- Copy coalescing.
- Scheduling-aware allocation.
- Spill-cost estimation.

## 17.6 Physical-register optimization

After allocation, the compiler MUST examine physical instruction sequences again.

It MUST investigate redundant moves, stack traffic, reloads, and physical-register scheduling opportunities.

## 17.7 Instruction scheduling

The scheduler MUST use a dependency graph.

The graph MUST distinguish:

- True dependencies.
- Anti-dependencies.
- Output dependencies.
- Memory dependencies.
- Flag dependencies.
- Control dependencies.

## 17.8 Multiple scheduling strategies

The compiler SHOULD compare latency-oriented, throughput-oriented, and register-pressure-aware schedules for important kernels.

## 17.9 Software pipelining

Applicable loop bodies MUST be investigated for software pipelining.

The compiler MUST preserve loop-carried dependencies.

## 17.10 Loop unrolling

The compiler MUST evaluate multiple unroll factors where the workload justifies it.

Excessive unrolling that damages instruction-cache or register behavior MUST be rejected.

---

# PART XIII. TRACE OPTIMIZATION AND PROFILE FEEDBACK

# 18. Hot-Path and Trace Engineering

## 18.1 Identification

The compiler SHOULD collect execution profiles identifying:

- Hot functions.
- Hot basic blocks.
- Hot loops.
- Frequently executed traces.
- Branch distributions.
- Memory access patterns.
- Call frequencies.
- High-cost operations.

## 18.2 SSA

The compiler SHOULD use SSA-based optimization before machine lowering.

## 18.3 Trace representation

A hot trace SHOULD be represented with:

- Values.
- Dependencies.
- Control flow.
- Branch probabilities.
- Memory effects.
- Alias information.
- Loop relationships.
- Constants.
- Target-specific constraints.

## 18.4 Trace transformations

The compiler SHOULD apply:

- Constant propagation.
- Common subexpression elimination.
- Dead-code elimination.
- Loop-invariant code motion.
- Strength reduction.
- Redundant load removal.
- Safe store elimination.
- Inlining.
- Register-aware transformations.
- SIMD conversion.
- Instruction scheduling.

## 18.5 Guarded specialization

Specialized traces MAY be generated for verified input conditions.

Guards MUST be correct.

Fallback implementations MUST remain available.

## 18.6 Runtime JIT

Runtime JIT compilation is not required by HPCS.

If implemented, it MUST satisfy code-memory lifecycle, W^X, control-flow security, synchronization, and deoptimization requirements.

---

# PART XIV. X86-64 ASSEMBLY

# 19. x86-64 Architecture Profile

## 19.1 Architecture declaration

Every x86-64 binary MUST declare:

- Minimum ISA.
- Optional extensions.
- ABI.
- Operating-system assumptions.
- Object format.
- Compiler profile.
- CPU feature detection policy.

## 19.2 General-purpose registers

The available general-purpose register model MUST account for:

- RAX.
- RBX.
- RCX.
- RDX.
- RSI.
- RDI.
- RBP.
- RSP.
- R8-R15.
- RIP.
- RFLAGS.

## 19.3 Vector registers

The optimizer MUST support appropriate vector register models:

- XMM.
- YMM.
- ZMM.

Mask registers MUST be modeled where the target supports them.

## 19.4 Instruction families

The compiler MUST maintain target-aware support for relevant instructions including:

**Data movement**

MOV, MOVZX, MOVSX, MOVSXD, LEA.

**Arithmetic**

ADD, SUB, ADC, SBB, MUL, IMUL, DIV, IDIV.

**Logical**

AND, OR, XOR, NOT, TEST.

**Shifts and rotations**

SHL, SHR, SAR, ROL, ROR, SHRD, SHLD.

**Conditional operations**

CMOVcc, SETcc, CMP, TEST.

**Bit manipulation**

BEXTR, BZHI, PDEP, PEXT, BLSI, BLSMSK, BLSR.

**Bit counting**

POPCNT, LZCNT, TZCNT.

**Advanced arithmetic**

MULX, ADCX, ADOX where supported.

**SIMD**

SSE, AVX, AVX2, AVX-512.

**Vector arithmetic**

FMA, VNNI, AVX-VNNI and relevant variants where supported.

**Vector crypto**

AES-NI, VAES, PCLMULQDQ, VPCLMULQDQ, GFNI.

**Memory**

Ordinary, aligned, unaligned, streaming, masked, gather, and scatter forms where supported.

**Atomic**

LOCK operations and other applicable atomic instructions.

**Prefetching**

Supported prefetch instructions and cache-management operations where relevant.

**Advanced extensions**

AMX and other applicable architecture-specific extensions MUST be considered when the processor and operating system support them and the workload benefits.

The instruction inventory MUST be versioned as processor capabilities evolve.

## 19.5 Register constraints

The register allocator MUST understand:

- Caller-saved registers.
- Callee-saved registers.
- Register aliases.
- Partial registers.
- Vector register widths.
- Mask registers.
- Fixed-register instructions.

## 19.6 Partial-register engineering

Unnecessary partial-register dependencies MUST be eliminated where they harm the target.

32-bit register writes MUST use their architectural zero-extension behavior correctly.

## 19.7 Address generation

The optimizer MUST explore LEA and other appropriate address-generation alternatives.

Address-generation resource pressure MUST be part of cost analysis.

## 19.8 Carry chains

The compiler SHOULD optimize multiword arithmetic using appropriate carry instructions.

ADC, SBB, ADCX, and ADOX MUST have exact modeled flag semantics.

## 19.9 Bit manipulation

BMI1/BMI2 and related instructions MUST be investigated for suitable operations.

PDEP and PEXT MUST be measured because their costs differ materially between processor families.

## 19.10 Branching

Branch, conditional-move, and branchless alternatives MUST be compared where relevant.

## 19.11 SIMD

The compiler MUST compare suitable SIMD implementations.

AVX-512 MUST NOT automatically be selected over AVX2.

Its effects on:

- Frequency.
- Register pressure.
- Code size.
- Execution resources.
- Memory bandwidth.

MUST be evaluated.

## 19.12 AVX transitions

AVX-to-legacy-SSE transition effects MUST be investigated where relevant.

`vzeroupper` MUST be inserted only when necessary under the target and calling context.

## 19.13 Prohibited x86 instructions

The following MUST NOT be used in ordinary user-mode application routines:

- CLI.
- STI.
- HLT.
- Unauthorized port I/O.
- Unauthorized privileged instructions.
- Unauthorized control-register modifications.
- Unauthorized model-specific register operations.

Unsupported encodings MUST NOT execute.

## 19.14 Restricted x86 instructions

| Instruction family | Restriction |
|---|---|
| x87 | Prohibited in new general-purpose floating-point kernels |
| MMX | Prohibited in new general-purpose SIMD code |
| LOOP | Requires measured justification |
| CPUID | Restricted to appropriate detection and system interfaces |
| RDTSC/RDTSCP | Restricted to measurement infrastructure |
| LOCK | Requires a documented atomic requirement |
| MFENCE/SFENCE/LFENCE | Requires an ordering, synchronization, or security requirement |
| PAUSE | Appropriate only for justified spin-wait behavior |
| SYSCALL | Restricted to controlled OS interface code |
| INT | Restricted to documented system or exception interface code |
| TSX | Requires an explicit transactional correctness and performance analysis |
| AVX-512 | Requires OS-state and performance validation |
| AMX | Requires appropriate OS permission and architectural-state handling |

## 19.15 ABI

System V AMD64 and Microsoft x64 MUST be separate implementation profiles.

The compiler MUST correctly handle:

- Argument registers.
- Return values.
- Preserved registers.
- Shadow space.
- Stack alignment.
- Red-zone behavior.
- Vector register preservation.
- Variadic calls.
- Unwind metadata.

---

# PART XV. AARCH64 ASSEMBLY

# 20. AArch64 Architecture Profile

## 20.1 Architecture declaration

Every AArch64 implementation MUST declare:

- Architecture level.
- Optional extensions.
- ABI.
- Object format.
- Platform.
- Compiler profile.
- Required architectural-state support.

## 20.2 General-purpose registers

The register model MUST include:

- X0-X30.
- W0-W30.
- SP.
- XZR/WZR.
- NZCV.

## 20.3 Vector and predicate registers

Where supported, the model MUST include:

- V0-V31.
- Z0-Z31.
- P0-P15.
- Applicable SME architectural state.

## 20.4 Register restrictions

X18 MUST follow platform-specific reservation rules.

X16/X17 MUST be treated as intra-procedure-call temporaries in relevant ABI conventions.

X29 and X30 MUST comply with frame and return requirements.

SP MUST maintain required alignment.

## 20.5 Instruction families

The backend MUST support and evaluate relevant:

**Arithmetic**

ADD, SUB, ADDS, SUBS, ADC, SBC.

**Multiplication**

MUL, MADD, MSUB, SMULL, UMULL.

**Division**

SDIV, UDIV.

**Logic**

AND, ORR, EOR, BIC, ORN.

**Bitfield**

UBFM, SBFM, BFM, EXTR.

**Conditional**

CSEL, CSINC, CSINV, CSNEG.

**Branching**

B, BL, BR, BLR, RET, B.cond, CBZ, CBNZ, TBZ, TBNZ.

**Memory**

LDR, STR, LDP, STP, LDUR, STUR.

**Atomics**

LDAR, STLR, LDAXR, STLXR, CAS and applicable LSE instructions.

**SIMD**

NEON.

**Scalable SIMD**

SVE, SVE2.

**Matrix/vector**

SME, SME2 where supported.

**Floating point**

FADD, FSUB, FMUL, FDIV, FMLA.

**Specialized arithmetic**

Dot-product, I8MM, BF16 and applicable extensions.

**Cryptography**

AES, SHA, PMULL, SM4 and relevant extensions.

**Memory optimization**

PRFM and applicable memory-management instructions.

**System synchronization**

DMB, DSB, ISB where required.

The ISA inventory MUST be maintained as architecture extensions evolve.

## 20.6 Arithmetic optimization

The compiler MUST consider:

- Immediate operands.
- Extended and shifted operands.
- Multiply-accumulate.
- Carry-chain operations.
- Bitfield instructions.
- Conditional selection.
- Combined address calculations.

## 20.7 Register allocation

The allocator MUST model the applicable general-purpose, vector, predicate, and special register constraints.

## 20.8 NEON

Suitable kernels MUST be evaluated for NEON vectorization.

## 20.9 SVE and SVE2

Where available, SVE and SVE2 implementations MUST be considered.

Vector-length assumptions MUST be explicit.

Vector-length-agnostic implementations SHOULD be preferred when appropriate.

## 20.10 SME and SME2

Matrix-intensive kernels SHOULD investigate SME/SME2 where supported.

The compiler MUST account for streaming mode, ZA state, architectural availability, and relevant ABI obligations.

## 20.11 LSE

LSE atomic operations MUST be compared with suitable exclusive-access implementations where relevant.

The fastest implementation MUST be selected based on the target contention pattern.

## 20.12 Barriers

DMB, DSB, and ISB MUST have explicit architectural justifications.

Unnecessary barriers MUST be eliminated.

## 20.13 Prohibited operations

Unauthorized privileged operations and unsupported system-register accesses are prohibited.

## 20.14 ABI

The applicable AArch64 procedure-call standard and platform-specific ABI MUST be respected.

Vector state, preserved registers, stack behavior, and unwind information MUST comply with the actual platform contract.

---

# PART XVI. SIMD AND DATA-PARALLEL OPTIMIZATION

# 21. SIMD Engineering

## 21.1 Mandatory investigation

Every suitable data-parallel kernel MUST be evaluated for SIMD.

## 21.2 Vector alternatives

The compiler MUST investigate applicable:

- Compiler auto-vectorization.
- Explicit intrinsics.
- Handwritten vector assembly.
- Vector-length-agnostic implementations.
- Masked operations.
- Gather/scatter alternatives.
- Horizontal reduction strategies.

## 21.3 Register pressure

SIMD transformations MUST account for vector register pressure.

## 21.4 Tail handling

Tail handling MUST be considered as part of the complete loop implementation.

A vectorized loop that requires an unnecessarily expensive tail MUST be evaluated against alternative strategies.

## 21.5 Alignment

Alignment requirements MUST be proven.

Unaligned forms MUST be considered when their actual target performance is competitive.

## 21.6 Vector-width selection

Wider vectors MUST NOT automatically win.

The AOE MUST compare applicable widths.

## 21.7 Numerical semantics

Floating-point vectorization MUST preserve the required numerical contract.

---

# PART XVII. MEMORY AND EXECUTION SATURATION

# 22. Execution Feed Contract

## 22.1 Instruction feed

The compiler MUST consider instruction fetch, decode, branch prediction, micro-op caching where applicable, and instruction footprint.

## 22.2 Execution feed

The compiler MUST consider dependency chains, register availability, scheduling, execution resources, and SIMD utilization.

## 22.3 Data feed

The compiler MUST consider cache behavior, memory bandwidth, latency, TLBs, prefetching, and memory-level parallelism.

## 22.4 Work feed

Multithreaded components MUST consider task availability, queue contention, scheduling, idle cores, and load balancing.

## 22.5 Starvation elimination

Identified avoidable starvation MUST be investigated.

## 22.6 Throughput accounting

Long-running streaming workloads MUST report useful work completed in one-second intervals.

## 22.7 Roofline analysis

Suitable computational kernels SHOULD undergo roofline analysis.

P <= min(P_peak, B_memory × I)

The relevant hardware values MUST be measured or documented.

## 22.8 No artificial saturation

Useless instructions and artificial memory transfers are prohibited.

The only meaningful saturation is useful-work saturation.

---

# PART XVIII. CONCURRENCY

# 23. Multithreaded Engineering

All concurrent C code MUST obey the C memory model.

Every concurrent structure MUST specify:

- Ownership.
- Synchronization.
- Memory ordering.
- Lifetime.
- Reclamation.
- Failure behavior.
- Progress properties.

Atomic operations MUST use the weakest proven sufficient ordering.

Custom assembly atomic sequences MUST have an explicit language-level synchronization contract.

False sharing MUST be investigated.

Unbounded busy waiting is prohibited.

Task scheduling MUST minimize unnecessary overhead.

NUMA locality MUST be considered where relevant.

Multithreaded kernels MUST be benchmarked across relevant worker counts.

---

# PART XIX. FLOATING-POINT ENGINEERING

# 24. Numerical Requirements

Floating-point behavior MUST be explicitly documented.

Fast-math transformations MUST NOT be enabled globally without a relaxed numerical contract.

FMA contraction, reassociation, precision reduction, NaN behavior, infinity, signed zero, rounding, denormals, and reproducibility MUST be considered.

A faster approximation MAY be used only if the component's accepted numerical error is established and verified.

---

# PART XX. FORMAL VERIFICATION

# 25. Correctness Requirements

## 25.1 Universal requirement

Every component MUST have an appropriate correctness contract.

Every optimized assembly implementation MUST be verified against its declared reference semantics.

## 25.2 Formal methods

Formal verification SHOULD be used where the semantic model and proof obligations permit it.

Applicable methods include:

- SMT equivalence.
- Theorem proving.
- Symbolic execution.
- Model checking.
- Abstract interpretation.
- Translation validation.
- Property-based verification.
- Machine-checked instruction semantics.

## 25.3 Proof records

The compiler MUST distinguish:

- Proven properties.
- Tested properties.
- Assumed properties.
- Unsupported properties.

## 25.4 Counterexamples

Solver-generated counterexamples MUST be retained where applicable.

## 25.5 Solver failure

An invalid, incomplete, unknown, or timed-out result MUST NOT replace a verified incumbent.

---

# PART XXI. BENCHMARKING

# 26. Performance Acceptance

Every identified hot function MUST have benchmark records.

Every handwritten assembly implementation MUST be compared against the strongest applicable compiler implementation.

Measurements SHOULD include:

- Wall-clock time.
- Cycles.
- Instructions.
- IPC.
- Branch misses.
- Cache misses.
- Memory bandwidth.
- Operations per second.
- Bytes per second.
- Latency distributions.
- Code size.
- Register spills.

Comparisons MUST control for:

- CPU model.
- ISA.
- Compiler version.
- Build flags.
- Input distribution.
- CPU affinity.
- Frequency.
- Thermal behavior.
- NUMA.
- Measurement overhead.

Long-running workloads SHOULD be tested for at least 60 seconds after initialization, with multiple independent trials.

Peak and sustained performance MUST be reported separately.

Static cost estimates MUST NOT be represented as actual speedups.

---

# PART XXII. SECURITY

# 27. Security Requirements

Performance MUST NOT excuse:

- Memory corruption.
- Invalid control transfers.
- ABI violations.
- Data races.
- Uncontrolled disclosure.
- Unverified speculative-execution exposure.
- Invalid privilege transitions.
- Disabled required control-flow protection.

Constant-time routines MUST avoid secret-dependent branches and memory access patterns.

Assembly MUST comply with platform security mechanisms.

---

# PART XXIII. BUILD AND RELEASE

# 28. Build Requirements

The build system MUST maintain distinct correctness, verification, and release configurations.

Every release MUST declare:

- Compiler.
- Compiler version.
- Language mode.
- Target triple.
- ABI.
- ISA.
- Optimization flags.
- LTO configuration.
- PGO configuration.
- Linker.
- Solver versions.
- Solver model versions.
- AOE version.
- Architecture cost model version.

Diagnostics MUST NOT be casually disabled.

Solver-generated optimization artifacts MUST be reproducible or have their deterministic search and verification records retained.

---

# PART XXIV. FINAL ACCEPTANCE

# 29. Mandatory Project Acceptance Requirements

Every HPCS project MUST satisfy all applicable requirements in this document.

Every production component MUST have defined behavior.

Every hot path MUST receive compiler and assembly investigation.

Every function MUST pass through deterministic machine-code optimization.

Every eligible machine region MUST be considered by the solver-assisted AOE.

Every architecture-specific implementation MUST satisfy its ABI.

Every accepted solver-generated transformation MUST be verified.

Every significant performance claim MUST have measurement evidence.

There are no reduced-compliance paths.

---

# APPENDIX A. COMPILER-INTERNAL AOE ARCHITECTURE

## A.1 Required logical pipeline

The HPCS compiler MUST implement the following logical sequence:

1. C23 frontend.
2. Preprocessor and language analysis.
3. Type and semantic validation.
4. High-level IR generation.
5. High-level optimization.
6. Target-specific lowering.
7. Machine Assembly IR generation.
8. Deterministic machine-code optimization.
9. AOE candidate-region formation.
10. SMT query construction.
11. Candidate assembly synthesis.
12. Equivalence verification.
13. Target cost evaluation.
14. Candidate selection.
15. Register allocation.
16. Physical-register optimization.
17. Scheduling.
18. Post-allocation verification.
19. Final machine-code validation.
20. Assembly emission.
21. Object generation.

The implementation MAY interleave some stages where necessary.

## A.2 Every function

Every generated function MUST pass through the deterministic machine optimization pipeline.

All eligible machine regions MUST be examined by the AOE.

Hot traces MUST receive expanded search.

## A.3 Opaque regions

Unrecognized or semantically unmodeled machine instructions MUST be treated as opaque.

The optimizer MUST NOT rewrite across opaque instructions when doing so could invalidate their state or memory effects.

## A.4 Inline assembly

GCC-style inline assembly is opaque to a conventional compiler except for the declared operands, constraints, clobbers, and control-flow information.

HPCS therefore requires semantic metadata or a parsed instruction representation before an inline assembly block may be rewritten.

Incorrectly modeled inline assembly MUST remain opaque.

## A.5 Standalone assembly

Standalone assembly MUST be parsed into a structured representation before solver optimization.

Unrecognized assembler directives, relocation-sensitive regions, macros with unknown expansion, and external symbols MUST form explicit optimization boundaries.

Only regions with complete semantic and relocation information MAY be transformed.

## A.6 Solver execution

The solver runs as part of the compiler's backend processing.

It MUST NOT be invoked by C source constant evaluation.

It MUST NOT be invoked by application runtime code.

It MUST NOT require an external user-facing optimization script.

---

# APPENDIX B. MANDATORY C PROHIBITION AUDIT

Every project MUST maintain an automated audit for:

- Variable-length arrays.
- `alloca`.
- `register`.
- C23 `auto` inference.
- `typeof`.
- `typeof_unqual`.
- `_Generic` outside approved compatibility interfaces.
- Bitfields.
- Flexible array members.
- Zero-length arrays.
- Computed goto.
- GNU nested functions.
- Statement expressions.
- Old-style function definitions.
- Non-prototype declarations.
- Direct and indirect recursion.
- `setjmp` and `longjmp`.
- Prohibited string functions.
- Prohibited conversion functions.
- Uncontrolled pointer casts.
- Unjustified `volatile`.
- Unverified compiler assumptions.
- Uncontrolled narrowing.
- Unnecessary dynamic allocation.
- Unverified inline assembly effects.

Static audits MUST be supplemented by compiler diagnostics and code review.

Macros and generated code MUST NOT be allowed to conceal prohibited features.

The audit MUST examine generated or preprocessed source where necessary.

---

# APPENDIX C. MANDATORY ASSEMBLY AUDIT

Every assembly unit MUST be checked for:

- Invalid instruction encodings.
- Unsupported ISA requirements.
- Incorrect operand widths.
- Incorrect register classes.
- Missing clobbers.
- Missing flag effects.
- Invalid stack behavior.
- Incorrect ABI preservation.
- Invalid alignment.
- Incorrect memory access widths.
- Incorrect addressing modes.
- Unmodeled atomic operations.
- Incorrect memory barriers.
- Invalid control flow.
- Unwind inconsistencies.
- Missing architecture security requirements.

Every hot assembly region MUST have an optimization record.

---

# APPENDIX D. REQUIRED SOLVER AUDIT

The AOE MUST verify:

- Semantic model identity.
- Instruction grammar validity.
- Register constraints.
- Flag behavior.
- Memory effects.
- ABI constraints.
- ISA requirements.
- Solver result status.
- Candidate cost.
- Candidate equivalence.
- Counterexample retention.
- Final code identity.

Every accepted candidate MUST be traceable to its original machine region.

---

# APPENDIX E. REQUIRED OPTIMIZATION RECORD

Every significant optimization MUST record:

1. Component identifier.
2. Original implementation.
3. Original machine code.
4. Compiler-generated alternative.
5. Handwritten assembly alternatives.
6. Solver-generated alternatives.
7. Target processor.
8. Compiler configuration.
9. ISA requirements.
10. Semantic contract.
11. Formal verification result.
12. Independent verification result where applicable.
13. Benchmark methodology.
14. Measured results.
15. Regressions.
16. Selected implementation.
17. Acceptance justification.

---

# APPENDIX F. GOVERNING PRINCIPLE

HPCS is not a style guide that encourages occasional low-level optimization.

It is a unified systems engineering standard that requires deliberate optimization from source semantics through executable machine instructions.

**Every component must be correct. Every generated function must undergo machine-level optimization. Every eligible assembly region must be available for formal search. Every identified hot path must face serious handwritten assembly competition. Every accepted implementation must earn its place through verification and measured performance.**

**END OF HPCS-STD-001 VERSION 1.5.0.**
