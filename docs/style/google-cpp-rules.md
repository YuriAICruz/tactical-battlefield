# Google C++ Style Guide: machine-checkable rule digest

Source: https://google.github.io/styleguide/cppguide.html (fetched 2026-11-30 in sections).
Target: C++20, MSVC, CMake, DLL with exported classes.

Read this first:
- Checks are grep/PCRE-style patterns (ripgrep syntax). They flag candidates, not certain violations. Confirm with the compiler, clang-tidy, or a human reading the code.
- "Fix" is the canonical Google fix. Where it conflicts with DLL/ABI needs, see the final section.
- Gaps: the "C++ Version", "Inclusive Language" and "Ownership" detail sections were only partly extracted. Entries marked (partial) need a re-check against the source.
- Auto column: `clang-format` = layout only, applied by `.clang-format`. `clang-tidy:<check>` = diagnostic, with a fix only where noted. `manual` = no safe automatic fix.

Shorthand used below: `Pascal` = PascalCase (no underscores). `snake` = snake_case. `kName` = k + mixed case.

---

## 1. Header Files (HDR)

- **HDR-01** Every `.cc` generally has an associated `.h`. Exceptions: unit tests and `.cc` files that only contain `main()`.
  - Check: list `.cc` files in `src/` with no same-stem `.h` and no `main(` (grep -L). Manual review.
  - Fix: add the header, or accept the exception.
  - Auto: manual.
- **HDR-02** Headers must be self-contained (compile alone) and end in `.h`.
  - Check: compile each header alone (`cl /c /TP /Zs <hdr>` or a generated TU that includes only that header).
  - Fix: add the missing includes to the header.
  - Auto: manual (compile-test). clang-tidy: `misc-include-cleaner` reports missing includes (not a Google check).
- **HDR-03** `.inc` files are non-self-contained, used sparingly. Only for unusual textual inclusion.
  - Check: `rg --files -g '*.inc'`. Review each.
  - Auto: manual.
- **HDR-04** Inline functions and templates that clients instantiate are defined in the header (directly or via an included header). `-inl.h` files are not allowed.
  - Check: `rg --files -g '*-inl.h'` must be empty.
  - Fix: merge `-inl.h` into the header.
  - Auto: manual.
- **HDR-05** Include guard format: `<PROJECT>_<PATH>_<FILE>_H_`, built from the full path from the source root. Example: `foo/src/bar/baz.h` in project `foo` gives `FOO_BAR_BAZ_H_`. The `#endif` carries a matching comment `// FOO_BAR_BAZ_H_`.
  - Check: `rg -n '^#ifndef ' <header>` and compare with the expected name; `rg -L '^#define [A-Z0-9_]+_H_$'` lists headers without a guard. Check the `#endif  // NAME_H_` comment with `rg '#endif\s+// [A-Z0-9_]+_H_$'`.
  - Fix: rename guard to the path-derived name; keep the `#endif` comment in sync.
  - Auto: clang-tidy `llvm-header-guard` or `llvm-header-guard` style is not Google; `google-build-*` does not cover guards. Auto-fixable only with a script. clang-tidy: none named.
- **HDR-06** Do not use `#pragma once` in Windows code. Use the Google include guard instead.
  - Check: `rg -n '#\s*pragma\s+once' --glob '*.h'` must be empty.
  - Fix: replace with HDR-05 guard.
  - Auto: manual (scripted replace).
- **HDR-07** Include what you use: include the header that declares each symbol you use. Do not rely on transitive includes.
  - Check: not greppable. Use clang-tidy `misc-include-cleaner` (`--fix` adds includes), or IWYU.
  - Auto: clang-tidy:misc-include-cleaner (partly, with `--fix`).
- **HDR-08** Forward declarations: avoid where possible; include the header instead. Do not forward-declare entities the project does not own. Never forward-declare `std::` symbols (UB).
  - Check: `rg -n '^\s*(class|struct|enum class)\s+\w+\s*;' --glob '*.h'` (candidates). `rg -n 'namespace\s+std\s*\{[^}]*(class|struct)\s+\w+\s*;'` for std forward-decls. Any `std::` forward declaration is a violation.
  - Fix: `#include` the real header (for std) or make the header cheap to include.
  - Auto: manual.
- **HDR-09** Define a function in a header only if it is short (about 10 lines or fewer). Longer bodies go in the `.cc`, unless performance requires it.
  - Check: parse headers for function bodies over 10 lines outside classes or templates (script; `clang-query`).
  - Fix: move the body to the `.cc`.
  - Auto: manual.
- **HDR-10** Any function defined in a header must be ODR-safe: `inline`, a function template, or defined inside a class body. Put header-defined bodies in an internal part (private section, `internal` namespace, or below a `// Implementation details only below here` comment).
  - Check: `rg -n '^[A-Za-z].*\)\s*\{' --glob '*.h'` at namespace scope without `inline`/`template`. Review hits.
  - Fix: add `inline` or move to `.cc`.
  - Auto: clang-tidy:misc-definitions-in-headers (reports; `inline` fix is manual).
- **HDR-11** Include order, in five groups, each separated by exactly one blank line: (1) related header; (2) C system and other `<x.h>` headers; (3) C++ standard library headers without extension; (4) other libraries' `.h`; (5) project headers. Sort alphabetically inside each group.
  - Check: a script over the include block that verifies group order and sort order. Regex for group 3: `^#include <[a-z_]+>$`. Regex for group 2: `^#include <[a-z_]+\.h>$`. Project headers: `^#include "`.
  - Fix: reorder per group.
  - Auto: clang-format (`IncludeBlocks: Regroup`, `SortIncludes: true` in Google style). Partial, see FMT-16.
- **HDR-12** Project headers are included by path from the source root, with no `.` or `..`. Example: `"base/logging.h"`.
  - Check: `rg -n '#include\s+"\.\.?/'`.
  - Fix: rewrite the path relative to the project root.
  - Auto: manual.
- **HDR-13** Angle brackets only for C/C++ standard headers, OS system headers, and rarely third-party headers. Project headers use quotes.
  - Check: `rg -n '#include\s+<' ` and review non-std, non-system hits.
  - Auto: manual.
- **HDR-14** Conditional system-specific includes may go after the other includes. Keep them small.
  - Check: `rg -n -B1 '#\s*if.*WIN|#\s*include' ` review placement.
  - Auto: manual.
- **HDR-15** C headers and C++ counterparts (`<stddef.h>`/`<cstddef>`) are interchangeable. Keep the file consistent with the codebase.
  - Check: `rg -n '#include\s+<c[a-z]+>'` vs `rg -n '#include\s+<[a-z]+\.h>'` in one project. Flag mixed use.
  - Auto: manual.

## 2. Scoping (SCP)

- **SCP-01** Put code in a namespace (few exceptions). Namespace names are unique, based on the project name and possibly its path.
  - Check: a `.h` with declarations at global scope other than `extern "C"` or macros. `rg -n '^(class|struct|enum|void|int|bool|auto)\b' --glob '*.h'` (candidates, excluding `extern "C"` blocks).
  - Fix: wrap in the project namespace.
  - Auto: clang-tidy:google-build-namespaces (flags anonymous namespace in headers; not a missing-namespace check).
- **SCP-02** No `using`-directives: `using namespace x;`.
  - Check: `rg -n 'using\s+namespace\s'`. Must be empty.
  - Fix: qualify names, or use specific `using x::y;` declarations in the `.cc`.
  - Auto: clang-tidy:google-build-using-namespace (diagnostic; fix not automatic). Also `misc-unused-using-decls`.
- **SCP-03** No inline namespaces.
  - Check: `rg -n 'inline\s+namespace'`.
  - Auto: manual.
- **SCP-04** Namespaces wrap the whole file after includes and forward declarations. Code inside is not indented.
  - Check: `rg -n '^\s+namespace\s'` for indented namespace lines; a namespace body with indentation is a violation.
  - Fix: remove the indent (clang-format handles it).
  - Auto: clang-format (`NamespaceIndentation: None`).
- **SCP-05** Close multi-line namespaces with a comment: `}  // namespace name`. Unnamed namespaces too: `}  // namespace`.
  - Check: `rg -n '^\}\s*$'` near namespace ends is hard. Script: match each `namespace X {` with its closing `}` and require `}  // namespace X` (two spaces before `//`).
  - Fix: add the comment.
  - Auto: clang-tidy:google-readability-namespace-comments (`--fix` supported).
- **SCP-06** Single-line nested namespaces (`namespace my_project::my_component {`) are preferred in new code, not required.
  - Check: optional. Style check only.
  - Auto: manual.
- **SCP-07** Do not declare anything in namespace `std`, including forward declarations. Include the header.
  - Check: `rg -n 'namespace\s+std\b'` in user code (must be empty), and `rg -n 'namespace\s+std\s*\{'`.
  - Auto: manual.
- **SCP-08** No namespace aliases at namespace scope in headers, except in explicitly marked internal namespaces. Elsewhere aliases need appropriate names.
  - Check: `rg -n '^\s*namespace\s+\w+\s*=' --glob '*.h'`.
  - Auto: manual.
- **SCP-09** Internal APIs use a namespace whose name contains `internal`. Give each library its own, named after the file, for example `gshoe::internal_widget`.
  - Check: a header that exposes implementation details outside `internal` namespaces. Manual review.
  - Auto: manual.
- **SCP-10** In `.cc` files, give non-exported definitions internal linkage: an unnamed namespace or `static`. Never use unnamed namespaces or `static` linkage in `.h` files.
  - Check: `.h` files: `rg -n 'namespace\s*\{' --glob '*.h'` must be empty. `.cc` files: nonmember free functions and variables not used elsewhere should be in an unnamed namespace (review).
  - Fix: move into `namespace { ... }  // namespace` in the `.cc`.
  - Auto: clang-tidy:misc-use-anonymous-namespace (applies `static` to `.cc`; fix available).
- **SCP-11** Prefer nonmember functions in a namespace over static members. Avoid completely global functions.
  - Check: classes whose members are all `static`: script over `class X { ... }` blocks with only `static` members. Flag except policy/trait classes.
  - Fix: convert to free functions in a namespace.
  - Auto: manual.
- **SCP-12** Do not create classes consisting only of static members, unless there is a good reason (policy class, trait, type semantics, closed interface).
  - Check: same as SCP-11.
  - Auto: manual.
- **SCP-13** Nonmember functions do not depend on external variables. They nearly always live in a namespace.
  - Check: manual review.
  - Auto: manual.
- **SCP-14** Local variables have the narrowest possible scope and are declared close to first use.
  - Check: declarations at top of a function followed by many unrelated lines. Manual.
  - Auto: manual (clang-tidy:misc-const-correctness can help with `const`, not scope).
- **SCP-15** Initialize variables in their declaration. Prefer brace init for containers: `std::vector<int> v = {1, 2};`.
  - Check: `rg -n '^\s*(?:std::)?[\w:<>, ]+\s+\w+;'` (uninitialized local declarations; review, PCRE needed: `rg -P`).
  - Fix: initialize at declaration.
  - Auto: clang-tidy:cppcoreguidelines-init-variables (diagnostic; fix not automatic).
- **SCP-16** Declare variables used by `if`, `while`, `for` in the statement, where possible.
  - Check: manual.
  - Auto: manual.
- **SCP-17** Costly-to-construct objects used in a loop are declared outside the loop.
  - Check: manual, or clang-tidy:performance-inefficient-*.
  - Auto: manual.
- **SCP-18** Objects with static storage duration must be trivially destructible. (A type is trivially destructible if it has no user-defined or virtual destructor and all bases and non-static members are trivially destructible.) Static function-local variables may use dynamic initialization.
  - Check: `rg -n '^\s*static\s+(?!constexpr)' ` at namespace scope; `rg -n 'static\s+(std::(map|set|unordered_map|string|vector|shared_ptr|unique_ptr))'` at namespace scope or as class static members.
  - Fix: `constexpr` `string_view`, trivial arrays, sorted arrays; or a function-local static reference to a never-deleted object (see SCP-21).
  - Auto: clang-tidy:cert-err58-cpp (diagnostic). `misc-` none. Otherwise manual.
- **SCP-19** Namespace- and class-scope static initialization must be marked `constexpr` or `constinit`. Unmarked non-local static variables are presumed dynamic and need review.
  - Check: `rg -n '^\s*(static\s+)?(?!.*(constexpr|constinit|const))\w[\w:<>,\s\*&]*\s+\w+\s*=' ` (candidates).
  - Fix: add `constexpr` or `constinit`.
  - Auto: clang-tidy:cppcoreguidelines-avoid-non-const-global-variables (diagnostic); `constinit` fix manual.
- **SCP-20** Dynamic initialization of non-local variables is generally forbidden. Allowed only if no program behavior depends on initialization order.
  - Check: manual, from the SCP-19 candidates.
  - Auto: manual.
- **SCP-21** Common replacements for global objects: `constexpr std::string_view`, char arrays, pointers to string literals, arrays with linear search for small collections, sorted arrays with binary search. Smart pointers are forbidden as static variables. Last resort: `static const auto& impl = *new T(args...);` in a function body.
  - Check: `rg -n 'static\s+(const\s+)?std::(unique_ptr|shared_ptr)'`. Must be empty at namespace or class scope.
  - Fix: apply the replacement above.
  - Auto: manual.
- **SCP-22** Global variables are acceptable only if the declaration alone could be `constexpr`. Document why otherwise.
  - Check: same candidates as SCP-19.
  - Auto: manual.
- **SCP-23** `thread_local` at namespace or class scope must have a compile-time constant initializer and be `constinit` (or rarely `constexpr`). A `thread_local` data member must also be `static`. Function-local `thread_local` has no such constraint.
  - Check: `rg -n 'thread_local' ` and inspect each non-function-local use for `constinit`. A `thread_local` non-static member is a violation.
  - Fix: add `constinit`, or make the member static, or move the variable into the function.
  - Auto: manual.

## 3. Classes (CLS)

- **CLS-01** Never call virtual functions from constructors (or destructors).
  - Check: manual, or clang-tidy:clang-analyzer-optin.cplusplus.VirtualCall.
  - Auto: diagnostic only.
- **CLS-02** Avoid initialization that can fail in constructors. When errors cannot be signaled, terminate, or use a factory function or `Init()`. Do not add `Init()` to objects with no other state that gates which public methods are valid.
  - Check: constructors calling file I/O, `LoadFrom`, `Open`, or `throw` (no throw allowed, see OTH-02). `rg -n 'Init\(\)'` for objects with no other state (manual).
  - Fix: factory function returning `std::optional` or `std::unique_ptr`, or make the state valid after construction.
  - Auto: manual.
- **CLS-03** Do not define implicit conversions. Every conversion operator and every constructor callable with one argument is `explicit`. Copy and move constructors are exempt. Constructors that take only a `std::initializer_list` may omit `explicit`. Constructors not callable with one argument may omit it.
  - Check: `rg -nP '^\s*(?!explicit)[A-Z]\w*\s*\(\s*(const\s+)?[\w:<>&*]+\s+\w+\s*\)\s*[;{:]'` inside class bodies (candidates); `rg -n 'operator\s+[\w:<>*&\s]+\s*\(\s*\)\s*(const\s*)?\{'` for conversion operators, and check each has `explicit`.
  - Fix: add `explicit`.
  - Auto: clang-tidy:google-explicit-constructor (`--fix` adds `explicit`). Conversion operators: clang-tidy:google-explicit-constructor also covers `operator T()`.
- **CLS-04** Every class's public API makes copyability and movability explicit.
  - Copyable class: declare the copy operations (may also declare moves).
  - Move-only class: declare the move operations.
  - Non-copyable and non-movable: delete the copy operations.
  - If a copy or move assignment is declared, also declare the matching constructor. If one copy operation is declared or deleted, declare or delete the other. Same for move.
  - Declarations may be omitted only when obvious (no private section, or a base or derived class of an obviously non-copyable base).
  - Check: classes with a user-declared destructor or any member of unique_ptr type and no `= delete`/`= default` for copy and move. Script using `class` blocks; `rg -n 'operator=\s*\('` without matching constructor.
  - Fix: add `= default`, `= delete`, or the matching operations.
  - Auto: clang-tidy:cppcoreguidelines-special-member-functions (diagnostic); rule-of-five fixes manual.
- **CLS-05** Do not make a type copyable or movable when copy or move meaning is unclear or costly. Define move operations for copyable types only when significantly more efficient.
  - Check: manual.
  - Auto: manual.
- **CLS-06** Prefer abstract base classes (protected ctor or dtor, or pure virtual) to prevent slicing. Avoid deriving from concrete classes.
  - Check: manual.
  - Auto: manual.
- **CLS-07** Use `struct` only for passive data carriers. All struct fields are public. A struct has no invariants relating its fields. Constructors, destructors, and helpers are allowed but must not enforce invariants. Everything else is `class`. If in doubt, use `class`. Stateless traits, metafunctions and some functors may be `struct` for STL consistency.
  - Check: `rg -n '^\s*(private|protected):'` inside a `struct` body (violation). `rg -nP '^struct\s+\w+\s*\{[^}]*\b(get|set|Validate|Check)'` (review).
  - Fix: change to `class`, or make fields public and remove invariants.
  - Auto: manual.
- **CLS-08** Prefer a `struct` over `std::pair` or `std::tuple` whenever elements can have meaningful names. Pairs and tuples are fine in generic code or to interoperate with existing APIs.
  - Check: `rg -n 'std::(pair|tuple)<'` in public APIs, return types.
  - Fix: named `struct`.
  - Auto: manual.
- **CLS-09** Composition over inheritance. Inheritance is for "is-a" only.
  - Check: manual.
  - Auto: manual.
- **CLS-10** All inheritance is `public`. For private implementation reuse, hold the base as a member.
  - Check: `rg -nP '^\s*(class|struct)\s+\w+\s*:\s*(?!public\b)'` (flags private or protected or default-private inheritance; `struct` default is public, so write `public` explicitly).
  - Fix: write `public`, or change to composition.
  - Auto: manual.
- **CLS-11** Mark classes not intended as bases `final`.
  - Check: manual (classes with virtual functions and no derived classes).
  - Auto: clang-tidy:cppcoreguidelines-special-member-functions (no); `misc-` none. Manual.
- **CLS-12** `protected` only for member functions that subclasses need. Data members are `private`.
  - Check: `rg -n '^\s*protected:' ` followed by data members (script).
  - Fix: move data members to `private`.
  - Auto: manual.
- **CLS-13** Every override has exactly one of `override` or `final`. Do not also write `virtual` on an override, including on destructors.
  - Check: `rg -nP '^\s*virtual\b[^;]*\boverride\b'` (must be empty). `rg -nP '^\s*(?!virtual)[^;]*\boverride\b'` without `override`/`final` on virtuals: script.
  - Fix: remove `virtual`; add `override`.
  - Auto: clang-tidy:modernize-use-override (`--fix`), and modernize-use-override also removes redundant `virtual`.
- **CLS-14** Multiple inheritance is allowed. Multiple implementation inheritance is strongly discouraged.
  - Check: classes with two or more non-interface bases that have data members.
  - Auto: manual.
- **CLS-15** Operator overloading only when meaning is obvious and consistent with built-ins. Overload only on your own types, in the same header, `.cc`, and namespace as the type. Avoid templated operator definitions where possible.
  - Check: `rg -n 'operator\s*(==|!=|<|>|<=|>=|<=>|\+|-|\*|/|\[\]|\(\)|=|<<|>>|->)'`, review each.
  - Auto: manual.
- **CLS-16** Non-modifying binary operators are non-member functions. For equality, define a non-member `operator==` and document when values are equal. If one obvious ordering exists, define `operator<=>` consistent with `operator==`. Avoid other comparison and ordering operators. Use a custom comparator instead of overloading `<` for `std::set`.
  - Check: `rg -n 'bool\s+operator\s*(<|>|<=|>=)'` inside class bodies (violation). Member `operator==` (must be non-member if binary).
  - Fix: convert to non-member, or `<=>`.
  - Auto: manual.
- **CLS-17** Never overload `&&`, `||`, `,`, or unary `&`. Do not define or use user-defined literals (`operator""`).
  - Check: `rg -n 'operator\s*(&&|\|\||,|&)\s*\('` and `rg -n 'operator\s*""'`. Must be empty.
  - Fix: remove the overload.
  - Auto: manual.
- **CLS-18** Data members are `private`, except constants. GoogleTest fixtures defined in `.cc` may use `protected` data members. Fixtures defined in `.h` have `private` data members.
  - Check: `rg -nP '^\s*(public|protected):'` followed by non-static data member declarations (script). Use `misc-non-private-member-variables-in-classes` for checking.
  - Fix: `private` plus accessors.
  - Auto: clang-tidy:cppcoreguidelines-non-private-member-variables-in-classes (diagnostic; `misc-` variant also exists).
- **CLS-19** Declaration order: sections `public`, `protected`, `private` (omit empty ones). Within each section: (1) types and aliases (`typedef`, `using`, `enum`, nested class/struct, friend types); (2) struct-only non-static data members; (3) static constants; (4) factory functions; (5) constructors and assignment operators; (6) destructor; (7) all other functions (static, non-static, friend); (8) all other data members (static and non-static).
  - Check: script over each class section ordering the categories. No simple regex.
  - Fix: reorder declarations.
  - Auto: manual.
- **CLS-20** Do not put large method definitions inline in the class body.
  - Check: method bodies in class bodies longer than about 10 lines (script).
  - Fix: move to `.cc`.
  - Auto: manual.

## 4. Functions (FUN)

- **FUN-01** Prefer return values to output parameters.
  - Check: non-const reference or pointer parameters in declarations that are not inputs: `rg -nP '\w+&\s+\w+\s*[,)]'` and `rg -nP '\w+\*\s+\w+\s*[,)]'` in function declarations. Review.
  - Fix: return the value, a `std::optional`, or a `struct`.
  - Auto: manual.
- **FUN-02** Return by value, or failing that by reference. Avoid returning raw pointers unless they may be null.
  - Check: `rg -nP '^\s*[\w:<>\s]+\*\s*\w+\s*\([^)]*\)\s*(const\s*)?[;{]'` (raw pointer return types). Review each for null-ability.
  - Fix: return by value or `std::unique_ptr` (ownership) or `const T&` (borrow). Document null.
  - Auto: manual.
- **FUN-03** Non-optional input parameters are values or `const` references. Non-optional output and in/out parameters are references.
  - Check: parameters passed by non-const `&` that are only read: manual.
  - Auto: clang-tidy:performance-unnecessary-value-param (value params that should be const refs; diagnostic).
- **FUN-04** Optional by-value input: `std::optional<T>`. Optional input where non-optional would be a reference: `const T*` (may be null). Optional output and in/out: non-const `T*`.
  - Check: manual.
  - Auto: manual.
- **FUN-05** Do not write functions that require a reference parameter to outlive the call. Copy the parameter, or pass a pointer and document its lifetime and non-null requirements.
  - Check: manual, from FUN-06 comments and stored `T&` members.
  - Auto: manual.
- **FUN-06** Input-only parameters come before output parameters. New input-only parameters go before outputs, not at the end. This may be overridden for consistency or variadic functions.
  - Check: manual.
  - Auto: manual.
- **FUN-07** Keep functions small and focused. No hard limit, but consider splitting a function that exceeds about 40 lines.
  - Check: script counting function body lines over 40. clang-tidy:readability-function-size (set `LineThreshold: 40`).
  - Fix: extract helpers.
  - Auto: diagnostic only.
- **FUN-08** Overload only if a call-site reader can tell which overload runs without checking. Overload only when there are no semantic differences. Put one umbrella comment before the first declaration of an overload set.
  - Check: manual.
  - Auto: manual.
- **FUN-09** Where a `const std::string&` and `const char*` overload pair exists, consider `std::string_view`.
  - Check: `rg -nP 'const\s+std::string&'` in overload pairs with `const char*`.
  - Fix: a single `std::string_view` overload.
  - Auto: manual.
- **FUN-10** Default arguments: allowed on non-virtual functions only when the default always has the same value. Banned on virtual functions. Banned where the default could evaluate differently at each call (`counter++`). Same restrictions as overloading. Prefer overloads when the gain is small.
  - Check: `rg -nP '\bvirtual\b[^;{]*=\s*[^,)]+[,)]'` (defaults on virtuals, must be empty).
  - Fix: remove the default and add an overload, or add the default in a non-virtual wrapper.
  - Auto: clang-tidy:google-default-arguments (diagnostic, flags defaults on virtual functions).
- **FUN-11** Leading return type by default (`int Foo(int x);`). Trailing (`auto Foo(int x) -> int;`) only when required (lambdas) or much more readable (complex template returns). Rare.
  - Check: `rg -n '\)\s*->\s*\w'` outside lambdas. Review.
  - Auto: manual.
- **FUN-12** Use `cpplint.py` to find style errors. It has false positives and negatives.
  - Check: `cpplint --recursive src`. Not an auto-fix.
  - Auto: manual.

## 5. Google-Specific Magic (GSM)

- **GSM-01** Run `cpplint.py` (CPPLINT) over the source tree and review its output.
  - Check: `cpplint --recursive --filter=-legal/copyright,-build/c++11 src include`. (Filter needs judgment for C++20 projects.)
  - Auto: manual.

## 6. Other C++ Features (OTH)

### Friends, exceptions, noexcept, RTTI, casting, streams
- **OTH-01** Friends extend but do not break encapsulation. Use sparingly (for example, a unit test class that needs the class under test). Most classes interact only through public members.
  - Check: `rg -n '^\s*friend\b'`. Review each.
  - Auto: manual.
- **OTH-02** Do not use C++ exceptions. This prohibits `std::exception_ptr` and `std::nested_exception` too. Windows code is the exception (see EXC-02).
  - Check: `rg -n '\b(throw|try|catch)\b'` in the user code (not MSVC or third-party headers). `rg -n 'std::(exception_ptr|nested_exception)'`.
  - Fix: return `std::optional`, `std::expected`-style results, or error codes.
  - Auto: clang-tidy:cert-err58-cpp (diagnostic). Also `bugprone-exception-escape`. Manual fix.
- **OTH-03** `noexcept` only when useful for performance and accurate (an escaping exception is fatal). Move constructors may be `noexcept`. Other functions needing it for performance: discuss first. With exceptions disabled (most Google settings), prefer unconditional `noexcept`. With exceptions enabled, use conditional `noexcept` only with simple type-trait conditions.
  - Check: `rg -n 'noexcept\s*\('` (conditional form; review).
  - Auto: clang-tidy:performance-noexcept-move-constructor (diagnostic); `modernize-use-noexcept` (fix).
- **OTH-04** Avoid `typeid` and `dynamic_cast`. RTTI is allowed in unit tests (factory verification, mocks). `dynamic_cast` is fine when program logic guarantees the type; prefer `absl::down_cast` (or `static_cast` with a checked invariant).
  - Check: `rg -n '\btypeid\s*\(|\bdynamic_cast\s*<'`. Review outside tests.
  - Fix: virtual methods or the Visitor pattern.
  - Auto: manual.
- **OTH-05** Do not hand-roll RTTI workarounds (type tags). A type-based decision tree is a design smell.
  - Check: `rg -n 'enum\s+class\s+\w*Type\b|\btype_tag\b|kind_'` (candidates).
  - Auto: manual.
- **OTH-06** No C-style casts `(int)x`, except casts to `void`. Use `T(x)` only when `T` is a class type. Choose the first applicable cast, in order: brace init for arithmetic (`int64_t{x}`); function-style cast for class types (`std::string(s)`); `absl::implicit_cast` for safe up-casts; `static_cast` for explicit up-casts or known down-casts; `absl::down_cast` for superclass-to-subclass pointers; `const_cast` only to remove `const`; `reinterpret_cast` only for unsafe pointer conversions where aliasing is understood; `std::bit_cast` for type punning.
  - Check: C-style cast regex: `rg -nP '\((?:const\s+)?(?:unsigned\s+|signed\s+)?(?:int|long|short|char|float|double|void\s*\*|[A-Za-z_]\w*\s*\*+)\)\s*[\w(&*]'`. `rg -n 'reinterpret_cast'` and `rg -n 'const_cast'` for review. Exclude `(void)` casts.
  - Fix: the cast in the order above.
  - Auto: clang-tidy:google-readability-casting (`--fix` rewrites C-style casts to C++ casts). Also `cppcoreguidelines-pro-type-cstyle-cast`.
- **OTH-07** Streams are for ad-hoc, developer-facing, human-readable I/O. Prefer a logging library over `std::cerr` and `std::clog`. Prefer `absl::StrCat` and similar over `std::stringstream`. Avoid streams for user-facing I/O or untrusted data. Avoid stateful stream APIs (`imbue`, `xalloc`, `register_callback`); error state is the exception. Use explicit formatting functions (for example `absl::StreamFormat`) over manipulators and format flags. Overload `<<` only for value types, printing only the user-visible value. For internals, use a named function such as `DebugString()`.
  - Check: `rg -n 'std::(cerr|clog)\b'`, `rg -n 'std::stringstream|std::ostringstream'`, `rg -n '\.imbue\(|xalloc\(|register_callback\('`.
  - Auto: manual.
- **OTH-08** Use prefix `++i` and `--i` unless the postfix result is needed.
  - Check: `rg -nP '\w+\+\+\s*;|\w+--\s*;'` as statement-only postfix. Review.
  - Fix: `++i` / `--i`.
  - Auto: clang-tidy:modernize-use-... none. Manual or clang-tidy:readability-... none. Manual (trivial sed).

### const, constexpr, integer and float types
- **OTH-09** Use `const` wherever meaningful and accurate: parameters, methods, non-local variables. Non-modified references are `const T&`, non-modified pointers `const T*`. Do not put `const` on by-value parameters in declarations (it may appear in the definition; it is not part of the signature). Declare methods `const` unless they change logical state or cannot be called concurrently. Const methods must be safe for concurrent calls; otherwise document the class as thread-unsafe. Local `const` is neither encouraged nor discouraged. Leading `const int*` is encouraged, not required, but match surrounding code.
  - Check: `rg -nP '^\s*(?:[\w:<>]+)\s+\w+\s*\((?:[^)]*,\s*)?const\s+\w+\s+\w+\s*[,)]'` (const by-value parameter in declaration; review). `rg -nP '(?<!const\s)\b[\w:]+&\s*\w+\s*[,)]'` (non-const ref in params; review).
  - Fix: remove the top-level `const` from by-value declarations; add `const` where a method does not mutate.
  - Auto: clang-tidy:misc-const-correctness (diagnostic, `--fix` adds `const` to locals; does not handle methods). clang-tidy:readability-make-member-function-const (fix available).
- **OTH-10** `constexpr` for true constants and the functions that support them. `constinit` to guarantee constant initialization of non-constant variables. `consteval` for compile-time only code. Do not complicate functions to make them `constexpr`. Do not use `constexpr` or `consteval` to force inlining.
  - Check: `rg -n 'constexpr\s+(inline\s+)?\w+\s+\w+\s*\('` (review). Manual.
  - Auto: manual.
- **OTH-11** Built-in integer types: only `int` for values not expected to be large (loop counters); assume at least 32 bits, do not assume more. Use `<cstdint>`-style exact-width types (`int16_t`, `uint32_t`, `int64_t`) when size matters (note: Google says `<stdint.h>`; `<cstdint>` is the same in C++20). Use `int64_t`/`uint64_t` for values that may reach 2^31 or more. Avoid unsigned types for non-negativity; use assertions. Omit `std::` on standard integer types. Container size returns use a type large enough for any use. When in doubt, use a larger type.
  - Check: `rg -nP '\b(long|short|unsigned|signed|long long)\b'` (review). `rg -nP '\bunsigned\s+(int|long|short|char|)'`.
  - Fix: `int`, `int32_t`, `int64_t`, etc. Note DLL ABI: changing exported signatures changes ABI.
  - Auto: clang-tidy:google-runtime-int (diagnostic; `--fix` rewrites `long` to `int64_t` in some cases; `unsigned` flagged, not rewritten).
- **OTH-12** Floating point: only `float` and `double` (IEEE-754). Do not use `long double`.
  - Check: `rg -n '\blong\s+double\b'`.
  - Fix: `double`.
  - Auto: manual (type change).
- **OTH-13** Architecture portability: print with type-safe tools (`absl::StrCat`, `absl::StrFormat`, `std::format`, `std::ostream`), not `printf`. Serialize transferred data with a library such as Protocol Buffers. Store addresses in `uintptr_t`. Brace-init 64-bit constants: `uint64_t{3} << 48`. Use portable float and integer types.
  - Check: `rg -n '\b(printf|sprintf|snprintf|fprintf|scanf)\s*\('`. `rg -n 'reinterpret_cast<\s*(int|long|unsigned)'`.
  - Fix: `std::format` or `std::ostream` for output; `uintptr_t` for addresses.
  - Auto: clang-tidy:cert-err33-c (partial), `clang-analyzer-security.insecureAPI.*`. Otherwise manual.

### Macros, null, sizeof, auto, initializers
- **OTH-14** Avoid macros, especially in headers. Prefer inline functions, enums, and `const` variables. Never use macros to declare C++ API pieces. No macro definitions in `.h` files. Define a macro right before use and `#undef` it right after. Do not `#undef` an existing macro to replace it; pick a unique name. Avoid `##` to generate names where possible. Exported macros have globally unique, uppercase names prefixed with the project namespace. Include guards are the accepted exception.
  - Check: `rg -n '^\s*#\s*define\b' --glob '*.h'` (must be only include guards, DLL export macros, and designated portability macros). `rg -n '^\s*#\s*define\b' --glob '*.cpp' --glob '*.cc'` (ensure a matching `#undef` exists). `rg -n '##'` in macros.
  - Fix: `constexpr`, `inline`, or `enum`.
  - Auto: clang-tidy:cppcoreguidelines-macro-usage (diagnostic), `modernize-macro-to-enum` (fix). `misc-macro-parentheses` also.
- **OTH-15** Use `nullptr` for pointers and `'\0'` for the null character. Do not use `0` or `NULL` as a null pointer.
  - Check: `rg -nP '=\s*0\s*;|==\s*0\b|!=\s*0\b' ` in pointer contexts (review); `rg -n '\bNULL\b'` (must be empty in new code).
  - Fix: `nullptr`.
  - Auto: clang-tidy:modernize-use-nullptr (`--fix`); `google-readability-casting` no. Yes: modernize-use-nullptr.
- **OTH-16** `sizeof(varname)` over `sizeof(type)`. Use `sizeof(type)` only for code unrelated to a specific variable, such as external data formats.
  - Check: `rg -nP 'sizeof\s*\(\s*(int|long|char|unsigned|float|double|[A-Z]\w*)\s*\)'` (review).
  - Fix: `sizeof(var)`.
  - Auto: manual.
- **OTH-17** `auto` only when it makes code clearer or safer, not merely to avoid typing. Local variables: use deduction to drop obvious type boilerplate; spell out types that carry information. Avoid `decltype(auto)` when a simpler form works. Return type deduction only for functions with very few `return`s, very little other code, and narrow scope; public header functions should almost never use it. Function parameters: explicit types. No `auto` parameters in non-lambda functions; use named template parameters. Lambda parameters needing a type use a template parameter. Structured bindings are encouraged; name fields with comments such as `/*field_name1=*/bound_name1`.
  - Check: `rg -n '\bdecltype\s*\(\s*auto\s*\)'`; `rg -nP '\(\s*auto\s+\w+\s*[,)]'` in non-lambda function parameter lists; `rg -n 'auto\s+\w+\s*\(' --glob '*.h'` (return type deduction in headers).
  - Fix: explicit types or named template parameters.
  - Auto: clang-tidy:modernize-use-auto (adds auto where type is repeated; opposite direction from some rules, so review). Parameter/return uses: manual.
- **OTH-18** Class template argument deduction (CTAD) only for templates that have at least one explicit deduction guide. `std` templates are presumed to qualify. CTAD follows the `auto` rules.
  - Check: manual (review `std::vector v{...}` style with user templates).
  - Auto: manual.
- **OTH-19** Designated initializers: only the C++20-compliant form, with designators in the same order as the struct's fields.
  - Check: `rg -nP '\{\s*\.\w+\s*='` and check order against the struct declaration (script). Non-C++20 forms (out-of-order, skipped designators) are violations.
  - Auto: clang-tidy: none. Compiler error with MSVC `/std:c++20` on wrong order (C2747/C2074 style). Manual.

### Lambdas, templates, concepts, modules, coroutines, library
- **OTH-20** Use lambdas where appropriate. Prefer explicit captures when the lambda may escape its scope. `[&]` only when the lambda's lifetime is obviously shorter than anything it captures. `[=]` only for a few variables in a short lambda where the captures are obvious; never implicit `this` capture; avoid long or complex default-by-value lambdas. Captures must refer to real enclosing variables. Do not use init-captures to introduce new names or change the meaning of existing ones; declare the variable first, then capture it.
  - Check: `rg -n '\[&\]|\[=\]|\[=,|\[&,'` (review; `[&]` on a lambda that may escape, e.g. stored into a member or returned, is a violation). `rg -nP '\[\w+\s*=\s*[^\]]*\]'` (init-capture; review).
  - Auto: clang-tidy:cppcoreguidelines-... none. `misc-` none. Manual. Lambda capture check: `bugprone-dangling-handle` partial.
- **OTH-21** Template metaprogramming: avoid complicated templates. Use only in a small number of low-level components. Hide metaprogramming in implementation details, document it, and make error messages actionable. Warning signs: recursive instantiation, type lists, metafunctions, expression templates, SFINAE, the `sizeof` detection trick.
  - Check: `rg -n 'std::enable_if|std::void_t|sizeof\s*\(\s*\w+\s*\(|template\s*<\s*typename\s*\.\.\.'`. Review.
  - Auto: manual.
- **OTH-22** Concepts: use sparingly, only where templates were used before C++20. Write `requires(Concept<T>)`, not `template<Concept T>`. Prefer constraints over template metaprogramming. Prefer standard library concepts over type traits when equivalent. Do not reimplement existing concepts or traits. Avoid `std::enable_if`-style constructs. Define new concepts rarely, and only internally in a library; do not expose them in headers. Do not define concepts that duplicate function bodies or add insignificant requirements. Concepts must be compiler-enforceable; other requirements go in comments, assertions, or tests.
  - Check: `rg -nP 'template\s*<\s*[A-Z]\w*\s+\w+\s*>'` (form `template<Concept T>` is a violation; use `requires`). `rg -n 'concept\s+\w+'` in headers (review exposure). `rg -n 'std::enable_if'`.
  - Fix: `template <typename T> requires Concept<T>`, or `requires(...)` clause.
  - Auto: manual.
- **OTH-23** Do not use C++20 modules.
  - Check: `rg -n '^\s*(export\s+)?import\s+\w+\s*;|export\s+module\b'`. Must be empty. Also CMake `CXX_SCAN_FOR_MODULES` must not enable modules.
  - Fix: traditional headers.
  - Auto: manual.
- **OTH-24** C++20 coroutines only through project-leads-approved libraries. Do not write your own promise or awaitable types.
  - Check: `rg -n 'co_await|co_yield|co_return|promise_type|await_ready'`. Review against approved libraries.
  - Auto: manual.
- **OTH-25** Do not use `<ratio>`, `<cfenv>` / `<fenv.h>`, or `<filesystem>`.
  - Check: `rg -n '#include\s*<(ratio|cfenv|fenv\.h|filesystem)>'` and `rg -n 'std::filesystem::|std::ratio|std::fe[a-z]+'`. Must be empty.
  - Fix: `std::` alternatives in the codebase, or Win32 / project wrappers.
  - Auto: manual.
- **OTH-26** Third-party libraries: use the library already used in the codebase for the problem. Otherwise prefer, in order: Abseil, the C++ standard library (minus the disallowed list), existing first-party libraries, other third-party libraries. Follow the codebase's policy.
  - Check: manual.
  - Auto: manual.
- **OTH-27** No nonstandard extensions: `__attribute__`, compiler intrinsics, `#pragma`, inline assembly, `__COUNTER__`, `__PRETTY_FUNCTION__`, statement expressions, VLAs, `alloca()`, `a ?: b`. Portability wrappers may use them when they come from a designated project-wide portability header.
  - Check: `rg -n '__attribute__|__COUNTER__|__PRETTY_FUNCTION__|\balloca\s*\(|__asm|__asm__|__asm\b'`; `rg -n '#\s*pragma\b'` (the Windows section permits some, see EXC-02); `rg -nP '\w+\s*\?\s*:'` (GNU `a?:b`, review). VLA: `rg -nP '\b(int|char|float|double|\w+)\s+\w+\s*\[\s*[a-z_]\w*\s*\]\s*;'` (review).
  - Fix: standard C++ or portable wrappers.
  - Auto: clang-tidy:clang-diagnostic-vla / `-Wvla` (diagnostic). Pragmas: manual.

### Aliases and switch
- **OTH-28** Prefer `using` to `typedef` in new code.
  - Check: `rg -n '\btypedef\b'` in new code (must be empty).
  - Fix: `using X = Y;`.
  - Auto: clang-tidy:modernize-use-using (`--fix`). Also `google-` none.
- **OTH-29** Public aliases are part of the API. Document intent, including whether the alias is guaranteed identical to the aliased type. Do not add public aliases just to save typing in implementation code. No namespace aliases in public APIs. Local convenience aliases are fine in function bodies, private class sections, internal namespaces, and `.cc` files.
  - Check: `rg -n 'using\s+\w+\s*=' --glob '*.h'` outside `private:` or `internal` and without a doc comment above it (review).
  - Auto: manual.
- **OTH-30** `switch`: always include `default` unless the switch is over an enum. If `default` should never run, treat it as an error (for example `LOG(FATAL)`, or `DCHECK`-style). Annotate intentional fall-through with `[[fallthrough]];`. Consecutive case labels with no code between need no annotation.
  - Check: a `switch` with no `default:` on a non-enum (script). `rg -n 'fallthrough|FALLTHROUGH' ` vs `rg -n 'case .*:'` with no break before the next case and no annotation (review).
  - Fix: add `default:`; add `[[fallthrough]];`.
  - Auto: clang-tidy:bugprone-branch-clone (diagnostic), clang-tidy:clang-diagnostic-implicit-fallthrough (diagnostic, MSVC `/W4` `C26819` equivalent). Adding default: manual.

## 7. Naming (NAM)

- **NAM-01** Names convey purpose to a new reader. Descriptiveness scales with scope. Avoid abbreviations unfamiliar outside the project. Do not abbreviate by deleting letters. Capitalize abbreviations as one word: `StartRpc()`, not `StartRPC()`. Universally known exceptions are fine (`i` for indices, `T` for template parameters).
  - Check: `rg -nP '\b[A-Z]{2,}[a-z]' ` no; `rg -nP '\b\w*(RPC|HTTP|URL|ID|XML|JSON)\w*\b'` (review, PascalCase requires `Rpc`, `Http`, `Url`, `Id`, `Xml`, `Json`). Short names: `rg -nP '\b[a-z]{1,2}\b'` (review).
  - Fix: rename.
  - Auto: clang-tidy:readability-identifier-length (diagnostic; enforces minimum length). Renames: manual, or clang-tidy:readability-identifier-naming for case (no abbreviation rule).
- **NAM-02** File names: all lowercase, words separated by `_` (default) or `-` (follow the project convention). `.cc` for sources, `.h` for headers, `.inc` for textual includes. Do not reuse names that exist in system include paths (`db.h`). Be specific: `http_server_logs.h`, not `logs.h`. A class `FooBar` lives in `foo_bar.h` and `foo_bar.cc`. Test files: `_test.cc` (`_unittest` and `_regtest` are deprecated).
  - Check: `rg --files --glob '*[A-Z]*'` (must be empty for source and header files). `rg --files --glob '*.cpp'` and `*.cxx` (must be `.cc` for Google-style, or the project's `.cpp`; see EXC-02 for the Windows exception). `rg --files --glob '*_unittest.cc' --glob '*_regtest.cc'`. Check for `class X` in `x.h`: script.
  - Fix: rename file (update CMake sources, includes).
  - Auto: manual (rename; CMake and includes must be updated).
- **NAM-03** Type names (classes, structs, type aliases, enums, type template parameters): PascalCase, no underscores. Example: `UrlTable`, `UrlTableProperties`, `enum class UrlTableError`.
  - Check: `rg -nP '\b(class|struct|enum(\s+class|\s+struct)?|using)\s+[a-z_]\w*' ` (violation); `rg -nP '\b(class|struct|enum)\s+\w*_\w*\b'` (underscore in type name).
  - Fix: rename to PascalCase. Renaming exported types changes the DLL ABI and mangled names; see the DLL section.
  - Auto: clang-tidy:readability-identifier-naming with `ClassCase: CamelCase`, `StructCase: CamelCase`, `EnumCase: CamelCase`, `TypeAliasCase: CamelCase`, `TemplateParameterCase: CamelCase` (`--fix` available but breaks exported API).
- **NAM-04** Concept names follow type names: PascalCase.
  - Check: `rg -nP '\bconcept\s+[a-z_]'`.
  - Auto: clang-tidy:readability-identifier-naming with `ConceptCase: CamelCase`.
- **NAM-05** Variables (including function parameters): `snake_case`. Examples: `a_local_variable`, `table_name`.
  - Check: `rg -nP '\b(int|bool|float|double|auto|std::\w+|[A-Z]\w*)\s+[A-Z]\w*\s*[=;,)]'` (PascalCase locals, review). Hungarian prefixes: `rg -nP '\b(m_|p[A-Z]|b[A-Z]|n[A-Z]|i[A-Z]|sz[A-Z]|dw[A-Z])\w*'`.
  - Fix: rename.
  - Auto: clang-tidy:readability-identifier-naming (`VariableCase: lower_case`, `ParameterCase: lower_case`). `--fix` for locals and params only.
- **NAM-06** Class data members (static and non-static): `snake_case` with a trailing underscore. Example: `table_name_`. Static constants follow constant naming instead (NAM-07).
  - Check: `rg -nP '^\s*(?!static\s+constexpr|static\s+const\b|const\b|constexpr\b)[\w:<>,\s\*&]+\s+[a-z]\w*(?<!_)\s*(=[^;]*)?;\s*$'` (missing trailing `_`, review within class bodies).
  - Fix: add `_` suffix.
  - Auto: clang-tidy:readability-identifier-naming with `PrivateMemberSuffix: _`, `ProtectedMemberSuffix: _`, `PublicMemberSuffix: ""` (Google says data members are private, so suffix applies to them; `--fix` works but renames members).
- **NAM-07** Struct data members: `snake_case` with no trailing underscore. Example: `num_entries`, `pool`.
  - Check: `rg -nP 'struct\s+\w+\s*\{[^}]*\b\w+_\s*;'` (trailing underscore in struct; script needed for multi-line). Review.
  - Fix: remove trailing `_`.
  - Auto: clang-tidy:readability-identifier-naming with `StructMemberCase: lower_case` and `StructMemberSuffix: ""`.
- **NAM-08** Constants: a `const` or `constexpr` variable with a fixed value for the program's duration (static storage) is `kCamelCase`. Underscores only in rare cases where capitalization cannot separate words (`kAndroid8_0_0`). Applies to global, namespace, static class members, template constants, and function-local static constants. Automatic-variable (local) constants are optional; either style is accepted. Do not use `k` for values that differ between calls. Examples: `kDaysInAWeek`, `kMaxAttempts`, `kLogTag`.
  - Check: `rg -nP '\bstatic\s+(const|constexpr)\s+[\w:<>\s\*&]+\s+(?!k[A-Z])[A-Za-z_]\w*\s*='` (static constant without `k`). Namespace-scope: `rg -nP '^(?:inline\s+)?(const|constexpr)\s+[\w:<>\s\*&]+\s+(?!k[A-Z])\w+\s*='`.
  - Fix: rename to `kName`.
  - Auto: clang-tidy:readability-identifier-naming with `ConstantCase: CamelCase`, `ConstantPrefix: k`, `GlobalConstantCase: CamelCase`, `GlobalConstantPrefix: k`, `ConstexprVariableCase: CamelCase`, `ConstexprVariablePrefix: k`, `StaticConstantCase: CamelCase`, `StaticConstantPrefix: k`. Member constants: `ClassConstantCase` etc.
- **NAM-09** Function names (including class and namespace-scope constant-like API functions): PascalCase. Examples: `AddTableEntry()`, `DeleteUrl()`, `OpenFileOrDie()`. Accessors and mutators may use snake_case: `count()`, `set_count(int count)`.
  - Check: `rg -nP '^\s*(static\s+|inline\s+|virtual\s+|explicit\s+|constexpr\s+)*[\w:<>\*&\s]+\s+[a-z]\w*\s*\(' ` (lowercase-start functions; accessor exceptions allowed, review).
  - Fix: rename to PascalCase, except accessor or mutator pairs.
  - Auto: clang-tidy:readability-identifier-naming with `FunctionCase: CamelCase`, `MethodCase: CamelCase`, and `IgnoreMethodsWithCase` or a regex excluding accessors. Renaming exported methods breaks the DLL ABI; see the DLL section.
- **NAM-10** Namespace names: `snake_case`. Top-level namespaces are globally unique and owned by one project or team; name them for that project or team and usually match directories. Nested namespaces avoid well-known names, especially `std` and `absl`. Names must be fully qualified in headers outside the namespace; unqualified aliases are generally banned.
  - Check: `rg -nP '\bnamespace\s+[A-Z]\w*'` (must be empty). `rg -nP '\bnamespace\s+(std|absl)\b'` (must be empty).
  - Fix: rename to snake_case.
  - Auto: clang-tidy:readability-identifier-naming with `NamespaceCase: lower_case`.
- **NAM-11** Enumerators (scoped and unscoped): constant style `kCamelCase`. Examples: `kOk`, `kOutOfMemory`. Not `OK` and not `OUT_OF_MEMORY`. New code must use constant style. Enum type name: PascalCase (NAM-03).
  - Check: `rg -nP 'enum\s+(class\s+|struct\s+)?\w+\s*(:\s*[\w:]+\s*)?\{[^}]*\b[A-Z][A-Z0-9_]{2,}\b'` (macro-style enumerators, review) and `rg -nP '\benum\b[^{]*\{[^}]*\b(?!k[A-Z])[A-Z]\w*\b'`.
  - Fix: rename to `kX`.
  - Auto: clang-tidy:readability-identifier-naming with `EnumConstantCase: CamelCase`, `EnumConstantPrefix: k`.
- **NAM-12** Template parameter names: type parameters use type naming (PascalCase, `typename T` style name). Non-type parameters follow variable or constant naming (`kCamelCase` for constants).
  - Check: `rg -nP 'template\s*<[^>]*\b(typename|class)\s+[a-z]\w*'`.
  - Fix: rename.
  - Auto: clang-tidy:readability-identifier-naming with `TemplateParameterCase: CamelCase` (type parameters; `T` allowed).
- **NAM-13** Macro names: all capitals with underscores and a project-specific prefix (example `MYPROJECT_ROUND(x)`). Macros are generally discouraged (OTH-14).
  - Check: `rg -nP '^\s*#\s*define\s+(?![A-Z][A-Z0-9_]*$)\w+'`.
  - Fix: rename; prefix exported macros with the project namespace.
  - Auto: clang-tidy:readability-identifier-naming with `MacroDefinitionCase: UPPER_CASE`, `MacroDefinitionPrefix` (project prefix, check only).
- **NAM-14** Alias names follow the same principles as other names, in the context where the alias is defined (NAM-03 for type aliases).
  - Check: see NAM-03 check for `using` lines.
  - Auto: clang-tidy:readability-identifier-naming with `TypeAliasCase`.
- **NAM-15** Exceptions: names analogous to existing C/C++ or STL entities may follow that entity's convention (`bigopen()` after `open()`, `uint`, `bigpos` after `pos`, `sparse_hash_map`, `LONGLONG_MAX` after `INT_MAX`). Rust interop names may follow Rust style.
  - Check: none. Use as a whitelist when a name check flags an entity mirroring a standard name.
  - Auto: manual (suppress with `NOLINT(readability-identifier-naming)` plus a reason).

## 8. Comments (CMT)

- **CMT-01** Use `//` or `/* */`, but be consistent. `//` is much more common.
  - Check: count per file: `rg -c '/\*'` vs `rg -c '//'`. Flag mixed style in the same file.
  - Auto: manual.
- **CMT-02** Each file starts with license boilerplate that matches the project's license.
  - Check: first line of each source and header file must contain the project license header (script; compare with the project's template).
  - Fix: add boilerplate.
  - Auto: manual.
- **CMT-03** A file declaring multiple user-facing abstractions gets a comment describing the collection and what does not belong there. Detailed docs go with each abstraction. If `frobber.h` has a file comment, `frobber.cc` and `frobber_test.cc` need none. Files with no associated header (e.g. `registered_objects.cc`) must have a file comment.
  - Check: `.cc` files with no matching `.h` and no comment in the first 20 lines (script).
  - Auto: manual.
- **CMT-04** Legal notice and author line: use the boilerplate for the project's license. Consider deleting the author line after significant changes. New files usually have no copyright notice or author line.
  - Check: `rg -n 'Author:|@author|Copyright'` in new files (review).
  - Auto: manual.
- **CMT-05** Every non-obvious class or struct has a comment on its purpose and use, with examples encouraged. The class comment covers when and how to use it, important considerations, synchronization assumptions, multithreading rules, and invariants. A small focused usage example is often helpful. Usage comments go with the `.h`; operation and implementation comments go with the `.cc`.
  - Check: a `class`/`struct` declaration with no `//` or `/**` comment in the preceding 3 lines (script).
  - Fix: add comment.
  - Auto: clang-tidy: none. Manual.
- **CMT-06** Almost every function declaration has a comment immediately before it. Exempt: simple, obvious functions (trivial accessors). Private methods and `.cc` functions are not exempt.
  - Check: a declaration (non-trivial) with no comment on the line above (script). Trivial accessors: body of one line.
  - Fix: add the comment.
  - Auto: manual.
- **CMT-07** Function comments: written with an implied subject "This function" and start with a verb phrase. ("Opens the file", not "Open the file".) Describe use, not mechanics. Cover where applicable: inputs and outputs (arguments named in backticks); for member functions, whether the object keeps reference or pointer arguments after the call; whether each pointer argument may be null and how null is handled; whether output or in-out state is appended or overwritten; performance implications. Do not be verbose or state the obvious. Overrides document only what is specific to the override, often nothing. Constructors document how arguments are handled (ownership transfer). Destructors document cleanup. Trivial cases may be skipped; destructors often have no header comment.
  - Check: function comments whose first word ends in `s` or is a noun and not an imperative verb (regex: `rg -nP '^\s*//\s*(?!(This|[A-Z][a-z]+s\b|Returns|Creates|Opens|Sets|Gets|Computes|Checks|Loads|Adds|Removes))'`. Review. Pointer params with no null note: manual.
  - Auto: manual.
- **CMT-08** Function definition comments (in `.cc`): explain anything tricky: coding tricks, a step overview, why an alternative was rejected, locking subtleties. Do not repeat the declaration comment. A brief recap is fine.
  - Check: manual.
  - Auto: manual.
- **CMT-09** Variables: descriptive names are the first documentation. Class data members: comment invariants not expressed by type and name, and sentinel values (`nullptr`, `-1`) when not obvious. `int num_events_;` needs no comment. Global variables: comment what they are, what they are used for, and why they are global when unclear.
  - Check: a non-obvious sentinel member (`= nullptr;` or `= -1;`) with no comment (regex `rg -nP '_\s*=\s*(nullptr|-1|0)\s*;' ` then check the line above).
  - Auto: manual.
- **CMT-10** Implementation comments: add them to tricky, non-obvious, interesting, or important code. Place them before complicated blocks. Do not state the obvious. Explain why, or make the code self-describing (e.g. `IsAlreadyProcessed(element)`).
  - Check: manual.
  - Auto: manual.
- **CMT-11** Unclear function arguments, in order of preference: (1) a named constant when the same literal means the same thing across calls; (2) replace a `bool` parameter with an `enum`; (3) an options class or struct for several options; (4) named variables for large or complex expressions; (5) last resort: an inline comment at the call site, e.g. `/*completion_callback=*/nullptr`.
  - Check: calls with bare `true`, `false`, or numeric literals as arguments: `rg -nP '\w\(\s*[^()]*,\s*(true|false|nullptr|\d+)\s*[,)]'` (review; Google prefers a named constant or enum).
  - Fix: apply the preference order.
  - Auto: clang-tidy:bugprone-argument-comment (checks inline `/*name=*/` comments; diagnostic), clang-tidy:google-... none. Enum change: manual.
- **CMT-12** Punctuation, spelling, grammar: readable narrative text, capitalized, with punctuation. Complete sentences are more readable than fragments. Short end-of-line comments may be less formal, but be consistent.
  - Check: manual. Light heuristic: `rg -nP '//\s*[a-z]'` (lowercase-starting comment; review).
  - Auto: manual.
- **CMT-13** TODO comments: for temporary, short-term, or good-enough code. Format: `TODO` in all caps, then a parenthesized identifier, then a colon. Examples: `// TODO(bug 12345): ...`, `// TODO(example.com/my-design-doc): ...`, `// TODO(username): ...`. Time-based TODOs name a date (e.g. "Fix by November 2005") or an event. When you add a TODO, your own name normally goes in the parentheses.
  - Check: `rg -nP '\bTODO\b(?!\()'` (missing parentheses; must be empty); `rg -nP '\bTODO\(\w*\)\s*[^:]'` (missing colon; review). `rg -nP '\b(todo|Todo|FIXME)\b'` (case or tag; review).
  - Fix: `TODO(name): text`.
  - Auto: clang-tidy:google-readability-todo (diagnostic; fix not automatic).

## 9. Formatting (FMT)

- **FMT-01** Maximum 80 characters per line. Exempt: comment lines that cannot be split without hurting readability, cut-and-paste or auto-linking content (example commands, URLs); string literals that cannot reasonably wrap (URIs, embedded languages, multiline help text), which should sit at namespace scope near the top of the file (outside tests); `#include` lines; header guards; using-declarations.
  - Check: `rg -n '.{81,}' --glob '*.{h,cc,cpp}'` then filter exempt lines (includes, guards, URLs in comments).
  - Fix: wrap. clang-format reflows code and comments.
  - Auto: clang-format (`ColumnLimit: 80`). Also clang-tidy: none. Exempt lines: suppress with `// NOLINT` or `clang-format off` around string blocks (needed for long literals).
- **FMT-02** Non-ASCII characters: use rarely; do not hard-code user-facing text, even in English. Use UTF-8 when needed (foreign data delimiters, test strings). Hex escapes are encouraged when clearer (e.g. `"﻿"`). Avoid the `u8` prefix where possible (semantics changed between C++17 and C++20). Do not use `char16_t`, `char32_t`, or `wchar_t`, except `wchar_t` with the Windows API.
  - Check: `rg -nP '[^\x00-\x7F]'` in source (review). `rg -n 'char16_t|char32_t|wchar_t'` (must be empty outside Windows API calls). `rg -n 'u8"'`.
  - Fix: escape or move text to resources.
  - Auto: manual. clang-tidy: none.
- **FMT-03** Spaces only, 2 spaces per indentation level. Editor inserts spaces for Tab.
  - Check: `rg -nP '^\t'` and `rg -nP '\t'` (must be empty in source). `rg -nP '^( {2})* {1}\S'` (odd-indent lines; review).
  - Fix: expand tabs.
  - Auto: clang-format (`IndentWidth: 2`, `UseTab: Never`). Windows: Visual Studio `.editorconfig` also works.
- **FMT-04** Function declaration and definition layout: return type on the same line as the name when it fits; parameters on that line when they fit. If parameters do not fit, wrap like call arguments, aligned with the first parameter. If the first parameter does not fit, break after `(` and indent parameters 4 spaces. If the return type and name do not fit, break between them with no indent for the name. The `(` stays on the name line with no space before or after it. The open brace goes at the end of the last declaration line with a space before it. Close brace on its own line, or on the same line as the open brace for an empty body. Body indent 2 spaces; wrapped parameters indent 4 spaces. Parameter names must be meaningful; a name may be omitted only if unused. Unused parameters obvious from context may omit the name; otherwise keep the type and comment out the name, e.g. `void Rotate(double /*radians*/) {}`. Attributes go at the very beginning of the declaration, before the return type, including macros that expand to attributes.
  - Check: `rg -nP '\w\s+\('` in function declarations (space before parameter `(`; review). `rg -nP '\(\s+\w'` (space after `(`). `rg -nP '\)\s*\{\s*$'` with no space before `{`: `rg -nP '\)\{'`.
  - Fix: reflow.
  - Auto: clang-format (`BreakBeforeBraces: Attach`, `AlignAfterOpenBracket: Align`, `ContinuationIndentWidth: 4`). Unused-param commenting: clang-tidy:misc-unused-parameters (fix available; adds `/*name*/`).
- **FMT-05** Lambdas: format parameters and bodies like functions, capture lists like comma-separated lists. Reference captures have no space between `&` and the name. Short lambdas may be inline in arguments.
  - Check: `rg -nP '\[&\s+\w'` (space after `&`).
  - Auto: clang-format.
- **FMT-06** Floating-point literals: always a radix point with digits on both sides, including exponent forms (`1248.0e6`, `-0.5L`, `1.0f`). Integer literals for floats are fine when exact.
  - Check: `rg -nP '\b\d+\.(?!\d)|\b\.\d+\b|\b\d+\.\d+[eE]\d+'` (review). `rg -nP '\b\d+[eE][+-]?\d+[fFlL]?\b'` (exponent without radix point).
  - Fix: add the radix point and a zero.
  - Auto: clang-format (partial, does not add zeros). clang-tidy:readability-... none. Manual.
- **FMT-07** Function calls: keep on one line if it fits. Otherwise wrap at `(` with continuation aligned to the first argument, or put all arguments on new lines with a 4-space indent. No space after `(` or before `)`. Minimize line count; several arguments per line unless readability suffers. For complex arguments, use a named variable, or place the argument on its own line with a comment. Structured arguments (e.g. matrix transform) may reflect their structure.
  - Check: `rg -nP '\w\(\s'` and `rg -nP '\s\)'` (review).
  - Auto: clang-format (`AlignAfterOpenBracket: Align`, `BinPackArguments: true`).
- **FMT-08** Braced initializer list: format like a function call, with braces as parentheses. With no preceding name, treat the name as zero-length. Wrapping and alignment follow function call rules.
  - Check: manual.
  - Auto: clang-format.
- **FMT-09** Loops and branches: keywords, conditions, and controlled statements separated by single spaces, not line breaks. Inside the condition or iteration: a space after each `;` unless the next token is `)` or another `;`; no space after `(` or before `)`. Controlled statements go in braces; break the line after `{` and before `}`. Exception (discouraged): braces may be omitted only when the whole statement fits on one line (with a space after `)`) or on two lines (line break after `)`, no braces). Not for `if ... else` or `do ... while`. Use braces for complex or lengthy statements; some projects require braces always. `case` blocks may or may not use braces; follow the chosen pattern. Empty loop bodies use `{}` or `continue`, never a lone `;`.
  - Check: `rg -nP '^\s*(if|for|while|else)\b(?!.*\{).*$'` (no brace; review against the exception). `rg -nP '\b(for|while)\s*\(.*\)\s*;\s*$'` (empty body with lone `;`). `rg -nP '\bif\s*\(' ` with no space after `if`: `rg -nP '\bif\('`.
  - Fix: add braces.
  - Auto: clang-tidy:readability-braces-around-statements (`--fix`), and google-readability-braces-around-statements (`--fix`). clang-format: `InsertBraces: true` (LLVM 17+) adds them.
- **FMT-10** Pointer and reference: no spaces around `.` or `->`. No space after `*` or `&` in expressions. In types and declarations: no space before `*` or `&`, a space between type and name (`char* c;`, `const std::string& str;`). Multiple declarators allowed (`int x, y;`) only without pointer or reference decoration (`int x, *y;` is disallowed).
  - Check: `rg -nP '\w\s+\*\w'` in declarations is ambiguous; use `rg -nP '\b(char|int|void|\w+)\s\*\s*\w+\s*[=;,)]'` (space before `*` in declaration; review). `rg -nP 'int\s+\w+\s*,\s*\*'` (disallowed multi-decl). `rg -nP '\w\s+\.\s*\w|\w\s+->\s*\w'`.
  - Fix: `T* p;`, `T& r;`.
  - Auto: clang-format (`PointerAlignment: Left`, `DerivePointerAlignment: false`). Google style sets `DerivePointerAlignment: true`, which overrides; see the .clang-format section.
- **FMT-11** Boolean expressions: when wrapped, be consistent. Google's common style puts operators like `&&` at the line end (leading operators also allowed). Use parentheses judiciously; avoid overuse. Use punctuation operators (`&&`, `||`, `!`, `~`), not `and`, `or`, `not`, `compl`.
  - Check: `rg -nP '\b(and|or|not|compl|bitand|bitor|xor)\b'` outside comments and strings (review). Wrapping style: review.
  - Fix: replace word forms with punctuation operators.
  - Auto: clang-tidy: none. clang-format handles wrapping.
- **FMT-12** Return values: no parentheses around a simple `return` expression. Use them only where an assignment would use them (complex expressions that wrap). `return` is not a function: never write `return(result);`.
  - Check: `rg -nP '\breturn\s*\(\s*[^;]*\)\s*;'` (review; `return (x + y) * z;` may be acceptable only if complex).
  - Fix: `return result;`.
  - Auto: clang-tidy:readability-redundant-... (readability-redundant-parentheses none in all clang-tidy versions; check name). Use `readability-simplify-boolean-expr` only for bool. Manual is safe.
- **FMT-13** Initialization: `=`, `()`, and `{}` are all acceptable. Beware `std::initializer_list` constructors, which a non-empty braced list prefers. Use parentheses to pick another constructor: `std::vector<int> v(100, 1);` vs `std::vector<int> v{100, 1};`. Empty `{}` calls the default constructor if available. Braces reject narrowing conversions: `int pi{3.14};` is an error.
  - Check: `rg -nP '\b\w+\s*\{\s*\d+\s*,\s*\d+\s*\}'` on containers (review for count-vs-values ambiguity).
  - Auto: clang-tidy:modernize-use-default-member-init (partial); manual otherwise.
- **FMT-14** Preprocessor: the `#` always starts at column 1, even inside indented code. Spaces after `#` (for example `# if`) are allowed but not required.
  - Check: `rg -nP '^\s+#\s*(if|ifdef|ifndef|define|include|endif|else|elif|pragma|undef)'` (indented directive; must be empty).
  - Fix: move `#` to column 1.
  - Auto: clang-format (`IndentPPDirectives: None`, the Google default). Note: Google style uses `IndentPPDirectives: None`; set it explicitly.
- **FMT-15** Class format: sections in `public`, `protected`, `private` order. Access labels indented 1 space; members indented 2 spaces. Base class names stay on the class-name line within 80 columns. Each access label except the first is preceded by a blank line (optional in small classes). No blank line after a label. Declaration order within sections follows CLS-19.
  - Check: `rg -nP '^ (public|protected|private):'` (must have 1 space); `rg -nP '^(public|protected|private):'` at column 0 (violation). Blank line before non-first label: script.
  - Auto: clang-format (`AccessModifierOffset: -1`, `IndentAccessModifiers: false`, `EmptyLineBeforeAccessModifier: LogicalBlock`).
- **FMT-16** Constructor initializer lists: on one line if it fits. If the signature and initializer list do not fit together, break before the colon and indent 4 spaces. For several members spanning lines, one member per line, aligned. A closing brace may share the opening brace's line if the body is empty and it fits.
  - Check: manual.
  - Auto: clang-format (`ConstructorInitializerIndentWidth: 4`, `BreakConstructorInitializers: BeforeColon`).
- **FMT-17** Namespace formatting: contents not indented. Close with `}  // namespace name` (FMT and SCP-05).
  - Check: SCP-04 and SCP-05.
  - Auto: clang-format (`NamespaceIndentation: None`) and clang-tidy:google-readability-namespace-comments.
- **FMT-18** Horizontal whitespace:
  - No trailing whitespace. Remove it on any line you change, or in a dedicated cleanup. Do not introduce it.
  - Two spaces before end-of-line comments.
  - A space before `{` (except `{}` empty braces, which have no inner space).
  - No space before `;`.
  - Braced init list inner spacing is optional but must be symmetric.
  - Spaces around `:` in inheritance and constructor initializer lists.
  - Inline function bodies have spaces inside the braces: `{ return x; }`.
  - Loops and conditionals: space after `if`, `for`, `while`, `switch`; spaces around `else`; no padding inside parentheses (padding allowed if consistent); space after `;` in `for`; spaces around `:` in range-for; no space before a `case` colon, a space after it if code follows on the same line.
  - Operators: assignment operators always spaced; other binary operators usually spaced; no space inside parentheses; no space between unary operators and operands.
  - Templates and casts: no spaces inside `<` `>`, before `<`, or between `>` and `(` in a cast; no space between type and `*` in `std::vector<char*>`.
  - Check: `rg -nP '\s+$'` (trailing whitespace; must be empty in changed lines). `rg -nP '\S\s{2,}//'`? (end-of-line comment spacing: `rg -nP '\S [/]{2}'` must be two spaces; review). `rg -nP '\bif\('` (no space after if). `rg -nP '\w\s+;'` (space before semicolon).
  - Auto: clang-format (`SpacesBeforeTrailingComments: 2`). Trailing whitespace: clang-format (`RemoveTrailingWhitespace` via editor; not a clang-format option). Use `git diff --check`.
- **FMT-19** Vertical whitespace: use sparingly to show structure. No blank lines at the start or end of a block. Blank lines separate related chunks (paragraph breaks). Within a statement or declaration, break lines only to meet the 80-column limit or to attach a comment to part of it.
  - Check: `rg -nP '\{\s*\n\s*\n'` (blank line right after `{`); `rg -nP '\n\s*\n\s*\}'` (blank line before `}`). Use `-U` with `rg`.
  - Fix: remove blank lines.
  - Auto: clang-format (`KeepEmptyLinesAtTheStartOfBlocks: false`, `MaxEmptyLinesToKeep: 1`).

## 10. Exceptions to the Rules (EXC)

- **EXC-01** Existing non-conformant code: diverge when modifying code written to another specification, to match local conventions. When unsure, ask the owner. Local consistency counts.
  - Check: when a file's convention differs from this digest, follow the file. Do not mass-rename in an unrelated change.
  - Auto: manual.
- **EXC-02** Windows code (rules that change for Windows):
  - No Hungarian notation (`iNum`, `szName`). Follow Google naming; use `.cc` for source.
  - Windows typedefs (`DWORD`, `HANDLE`) are fine when calling Windows APIs. Otherwise stay with C++ types (`const TCHAR*`, not `LPCTSTR`).
  - MSVC: warning level 3 or higher, and treat warnings as errors (`/W3`+ with `/WX`; `/W4` recommended).
  - No `#pragma once`. Use Google include guards from the project tree root.
  - Avoid nonstandard extensions such as `#pragma` and `__declspec`, unless required. `__declspec(dllimport/dllexport)` only through macros such as `DLLIMPORT` and `DLLEXPORT`.
  - Permitted deviations: multiple implementation inheritance for COM and some ATL/WTL classes; `_ATL_NO_EXCEPTIONS` with ATL (exceptions may be enabled to build the STL, but write no exception-handling code); precompiled headers (`StdAfx.h`, `precompile.h`) are not included explicitly except in `precompile.cc`, and the `/FI` compiler option includes them; resource headers (`resource.h`, macros only) need not follow these rules.
  - Check: `rg -n '#\s*pragma\s+once'`, `rg -n '__declspec\('` (only inside the DLLEXPORT/DLLIMPORT macro definition), `rg -nP '\b(i|sz|dw|lp|h)[A-Z]\w*'` (Hungarian, review), `rg -n 'LPCTSTR|LPCWSTR|LPSTR|LPCSTR|DWORD'` (typedefs only at the Win32 call boundary).
  - Auto: clang-tidy:readability-identifier-naming (Hungarian is not caught by config; add `IgnoreMembers: false` and regex, manual). MSVC: `/W4 /WX`.

## Composite .clang-format (Google)

```yaml
# .clang-format for C++20 / MSVC / DLL project. Based on Google.
BasedOnStyle: Google
Language: Cpp
Standard: c++20
ColumnLimit: 80
IndentWidth: 2
UseTab: Never
DerivePointerAlignment: false   # Google sets true; force Google pointer style
PointerAlignment: Left          # char* c; const std::string& s;
IncludeBlocks: Regroup
SortIncludes: CaseSensitive
IndentPPDirectives: None
NamespaceIndentation: None
AccessModifierOffset: -1
IndentAccessModifiers: false
EmptyLineBeforeAccessModifier: LogicalBlock
ConstructorInitializerIndentWidth: 4
ContinuationIndentWidth: 4
InsertBraces: true              # clang-format >= 17; adds braces
SpacesBeforeTrailingComments: 2
```

Notes:
- `BasedOnStyle: Google` already sets `ColumnLimit: 80`, `IndentWidth: 2`, `Standard: Auto`, `NamespaceIndentation: None`, and `IndentPPDirectives: None`. Setting them again is harmless and makes intent explicit.
- Regroup include categories so that `<x.h>` goes to a system group and `"project/x.h"` to the project group, matching HDR-11. Add `IncludeCategories` for third-party groups as needed.
- `InsertBraces` and `Standard` are not in older clang-format versions. Check `clang-format --version`.
- Do not run clang-format across the whole tree in one commit. Layout-only, separate commit.

## Composite .clang-tidy (Google subset plus naming)

```yaml
Checks: >
  -*,
  google-*,
  readability-identifier-naming,
  readability-braces-around-statements,
  readability-function-size,
  readability-identifier-length,
  modernize-use-nullptr,
  modernize-use-override,
  modernize-use-using,
  modernize-use-noexcept,
  misc-include-cleaner,
  misc-definitions-in-headers,
  misc-non-private-member-variables-in-classes,
  cppcoreguidelines-special-member-functions,
  cppcoreguidelines-macro-usage,
  cppcoreguidelines-avoid-non-const-global-variables,
  cert-err58-cpp,
  bugprone-argument-comment,
  bugprone-branch-clone,
  performance-unnecessary-value-param,
  performance-noexcept-move-constructor
WarningsAsErrors: ''
CheckOptions:
  - { key: readability-identifier-naming.NamespaceCase,        value: lower_case }
  - { key: readability-identifier-naming.ClassCase,            value: CamelCase }
  - { key: readability-identifier-naming.StructCase,           value: CamelCase }
  - { key: readability-identifier-naming.EnumCase,             value: CamelCase }
  - { key: readability-identifier-naming.EnumConstantCase,     value: CamelCase }
  - { key: readability-identifier-naming.EnumConstantPrefix,   value: k }
  - { key: readability-identifier-naming.TypeAliasCase,        value: CamelCase }
  - { key: readability-identifier-naming.TemplateParameterCase, value: CamelCase }
  - { key: readability-identifier-naming.FunctionCase,         value: CamelCase }
  - { key: readability-identifier-naming.MethodCase,           value: CamelCase }
  - { key: readability-identifier-naming.VariableCase,         value: lower_case }
  - { key: readability-identifier-naming.ParameterCase,        value: lower_case }
  - { key: readability-identifier-naming.PrivateMemberCase,    value: lower_case }
  - { key: readability-identifier-naming.PrivateMemberSuffix,  value: _ }
  - { key: readability-identifier-naming.ProtectedMemberCase,  value: lower_case }
  - { key: readability-identifier-naming.ProtectedMemberSuffix, value: _ }
  - { key: readability-identifier-naming.StructMemberCase,     value: lower_case }
  - { key: readability-identifier-naming.ConstantCase,         value: CamelCase }
  - { key: readability-identifier-naming.ConstantPrefix,       value: k }
  - { key: readability-identifier-naming.GlobalConstantCase,  value: CamelCase }
  - { key: readability-identifier-naming.GlobalConstantPrefix, value: k }
  - { key: readability-identifier-naming.ConstexprVariableCase, value: CamelCase }
  - { key: readability-identifier-naming.ConstexprVariablePrefix, value: k }
  - { key: readability-identifier-naming.MacroDefinitionCase, value: UPPER_CASE }
  - { key: readability-identifier-naming.ConceptCase,          value: CamelCase }
  - { key: readability-function-size.LineThreshold,            value: 40 }
  - { key: readability-identifier-length.MinimumParameterNameLength, value: 2 }
  - { key: readability-identifier-length.IgnoredVariableNames,  value: "^(i|j|k|x|y|z|T)$" }
```

Notes:
- `readability-identifier-naming` does not model "trailing underscore for data members plus lower_case for struct members" perfectly, because `StructMember*` and `PrivateMember*` are separate keys. The config above covers both.
- `ConstantCase` in clang-tidy may need `k` as its prefix. Verify the key names against the installed clang-tidy version (`clang-tidy --dump-config`).
- Google checks that must be disabled for this codebase (see the last section): `google-readability-namespace-comments` is fine; `google-explicit-constructor` is fine; `google-build-using-namespace` is fine. Reconsider `google-runtime-int` if the DLL exports `long`.
- Run `clang-tidy` with `-p build` (CMake `compile_commands.json`). On MSVC, use `clang-tidy --extra-arg=/EHsc`.

---

## Rules that commonly conflict with DLL exports / Unreal-style codebases

These are the places where the Google guide and a DLL or Unreal-style codebase disagree. Decide per project; record the decision in the project's own style doc.

1. **Exceptions (OTH-02) vs. Unreal and many C++ SDKs.** Unreal disables exceptions; Google bans them. Consistent. But if the DLL exposes an API that other code compiled with exceptions calls, do not let exceptions cross the DLL boundary (they are not portable across MSVC runtimes). Keep the ban.
2. **Exported names and ABI (NAM-03, NAM-09, NAM-06, OTH-11).** Renaming a type, method, or data member, or changing an integer width (`long` to `int64_t`), changes the mangled name or layout of exported symbols and breaks binary consumers. Apply naming and integer fixes only in one coordinated, version-bumped change. Never auto-fix exported symbols with clang-tidy `--fix`. Use `NOLINT` with a reason where the name is part of the ABI.
3. **`__declspec(dllexport/dllimport)` and macros (OTH-14, EXC-02).** Google allows these only through macros (`DLLEXPORT`, `DLLIMPORT`). That matches a DLL codebase. Those macros are exported macros: they need globally unique, uppercase, project-prefixed names (OTH-14, NAM-13), for example `BATTLEFIELD_DLL_EXPORT`. The macro definition itself lives in a header. Allowed as an exception.
4. **`#pragma` (OTH-27, EXC-02).** MSVC needs `#pragma warning`, `#pragma pack`, and `#pragma comment(lib, ...)`. Keep them but confine them to a portability header, as Google's nonstandard-extension rule allows.
5. **Include guards vs. `#pragma once` (HDR-05, HDR-06).** Google wants guards. Most MSVC projects use `#pragma once`. Google's Windows section says guards. Choose one and apply it project-wide. Guards are preferred by this digest.
6. **Source extensions (NAM-02, HDR-01).** Google uses `.cc`. Most MSVC projects use `.cpp`. The Windows section says `.cc`, but matching the existing project matters more (EXC-01). Keep `.cpp` if the project already uses it; do not rename every file in one change.
7. **Hungarian notation and Win32 typedefs (EXC-02, NAM-05).** Google bans Hungarian (`iNum`, `szName`) but allows Win32 typedefs at the API boundary. Keep Win32 types at the boundary, and convert to C++ types inside.
8. **Unreal-style names (`m_` prefix, `F`/`U`/`A`/`T`/`E` type prefixes, PascalCase members).** Google requires `snake_case_` data members (NAM-06), no type prefix (NAM-03), `kName` constants (NAM-08), and `kEnumerator` (NAM-11). Renaming an Unreal-style codebase breaks reflection (`UPROPERTY`, `UFUNCTION`) and generated code. Exempt generated and reflected types. Apply the Google naming only to code the project owns.
9. **Smart pointers (Ownership).** Google prefers `std::unique_ptr` and `std::shared_ptr`. Unreal uses `TSharedPtr`, `TUniquePtr`, `UObject*`, and garbage collection. Do not replace engine-managed pointers. Apply the Google rules to non-engine code only.
10. **RTTI and `dynamic_cast` (OTH-04).** Unreal uses `Cast<T>()` and `IsA()`, which are RTTI-backed. Google bans `dynamic_cast` and `typeid`. In Unreal-style code, `Cast<T>` is the engine's checked down-cast; treat it as allowed and wrap it in a project helper.
11. **Macros for reflection and logging (OTH-14, NAM-13).** `UPROPERTY`, `UFUNCTION`, `UCLASS`, `GENERATED_BODY`, and `check()`/`ensure()` are macros by design. Exempt them. Google's "define and `#undef` right after" rule applies only to project macros.
12. **Return by value vs. out parameters (FUN-01).** Unreal APIs often use out-parameters (`bool GetX(FVector& Out)`). Keep them for engine-facing APIs. New code follows FUN-01.
13. **Declaration order and `public:` first (CLS-19, FMT-15).** Unreal style often puts `public:` first and uses `GENERATED_BODY()` at the top of the class. The generated-body macro must stay where the tool requires it, even if it breaks CLS-19 ordering.
14. **Namespaces (SCP-01).** Unreal wraps code in `namespace` less often (it uses prefixed names). Google wants namespaces. Add project namespaces to new headers. Do not add namespaces to reflected types (`UCLASS` may not be in a namespace), and do not move engine-facing types.
15. **Integer types (OTH-11) and `size_t`/`int32`/`uint32` typedefs.** Unreal uses `int32`, `uint8`, `TArray::Num()` returning `int32`. Google asks for `<cstdint>`-style names. Treat `int32`, `uint32` (engine typedefs) as equivalent to `int32_t` in review. Do not rename them.
16. **Function length and `const` (FUN-07, OTH-09).** Engine-style `Tick()` or event handlers can be long. Accept the length for generated or engine-callback methods; still split logic.
17. **Trailing underscore on members (NAM-06) vs. `m_` prefix.** Unreal style is `m_Name` or `Name`; Google is `name_`. Do not rename both at once. Pick one per module.
18. **Concepts and `requires` (OTH-22).** Fine, but Unreal templates (`TEnableIf`, `TIsSame`) are not `std::enable_if`. Keep `TEnableIf` in engine-facing code; Google's "avoid `enable_if`" applies to new project code.
19. **Coroutines (OTH-24).** Google requires approved libraries only. Unreal has its own task system. Do not mix engine coroutines into project code without approval.
20. **`std::filesystem` (OTH-25).** Banned by Google; Unreal wraps platform I/O in `IPlatformFile`. Use the engine layer, not `std::filesystem`, in engine-facing code.
21. **`printf` family (OTH-13).** Unreal logs through `UE_LOG` and `FString::Printf`. Google bans `printf` for type safety. Keep `UE_LOG`/`FString::Printf` in engine code; use `std::format` or `absl::StrFormat` elsewhere.
22. **Macros for export and generated-type boilerplate (OTH-14).** Same as point 11; keep them.
23. **Designated initializers and aggregate initialization (OTH-19).** Unreal `USTRUCT` aggregates often rely on brace-init in a specific field order. Keep the order.

---

Coverage notes:
- Extracted in full: Header Files, Scoping, Classes, Functions, Google-Specific Magic, Other C++ Features, Naming, Comments, Formatting, Exceptions to the Rules.
- Partial: "C++ Version" (not extracted; assume C++20 is the project target), "Inclusive Language" (not extracted; applies to identifiers and comments, for example avoid `master`/`slave`, `blacklist`/`whitelist`), "Ownership and Smart Pointers" (summarized from a partial read), "Rvalue References" (summarized, complete).
- The naming check regexes are heuristics. Confirm each hit before changing code.
