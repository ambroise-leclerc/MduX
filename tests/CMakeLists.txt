# Tests for MduX Medical Device UI Library
#
# Built on the in-repo MduXTest framework (tests/framework/MduXTest.cppm +
# MduXTest.hpp) rather than a third-party framework - a zero-SOUP library
# should not depend on a framework it would itself need to qualify. See
# ADR-004/ADR-005 and issue #44 for the rationale.

include(${CMAKE_SOURCE_DIR}/cmake/MduXTestDiscovery.cmake)

# Test code is compiled at -O1 in optimised configurations (#386). This changes the harness, not the
# code under test: MduXCore, MduX and every host library are defined outside this directory and keep
# their configuration's flags, so the objects a test exercises are the objects that ship. (The
# generated screen, shader, model and scenario modules a few suites compile in directly are the
# exception: they are data plus small accessors, and their shipped copies are the examples'.) Test
# translation units were half of the whole build's compile time, and the -O3 pass was most of
# theirs - -O1 compiles them in about 60 % of the time. The ASan/UBSan jobs already run this suite
# at -O0, so nothing here depends on the harness being optimised.
#
# Directory-scoped on purpose: this rewrites only this directory's copy of the variables, so it
# reaches the test targets and SpecLab (added below by CPM) and nothing else.
#
# MSVC has no middle level that saves compile time (/O1 is a full optimiser tuned for size), so its
# test code is compiled /Od, which is what the GCC and Clang sanitizer jobs already do with -O0.
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    foreach(mdux_test_config RELEASE RELWITHDEBINFO MINSIZEREL)
        string(REGEX REPLACE "(^| )-O[23s]( |$)" "\\1-O1\\2"
               CMAKE_CXX_FLAGS_${mdux_test_config} "${CMAKE_CXX_FLAGS_${mdux_test_config}}")
    endforeach()
elseif(MSVC)
    foreach(mdux_test_config RELEASE RELWITHDEBINFO MINSIZEREL)
        string(REGEX REPLACE "(^| )[/-]O[12xs]( |$)" "\\1/Od\\2"
               CMAKE_CXX_FLAGS_${mdux_test_config} "${CMAKE_CXX_FLAGS_${mdux_test_config}}")
        string(REGEX REPLACE "(^| )[/-]Ob[123]( |$)" "\\1"
               CMAKE_CXX_FLAGS_${mdux_test_config} "${CMAKE_CXX_FLAGS_${mdux_test_config}}")
    endforeach()
endif()

# The MduXTest runner as one library, so its module interface is compiled once rather than once per
# executable that uses it (it was compiled eight times, #386). The macros in MduXTest.hpp still come
# in through each suite's include path.
add_library(mdux_test_framework STATIC)
target_sources(mdux_test_framework PUBLIC FILE_SET CXX_MODULES FILES framework/MduXTest.cppm)
set_target_properties(mdux_test_framework
    PROPERTIES
        CXX_STANDARD 23
        CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS OFF
)
if(TARGET __CMAKE::CXX23)
    set_target_properties(mdux_test_framework PROPERTIES CXX_MODULE_STD ON)
endif()
if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    target_compile_options(mdux_test_framework PRIVATE /experimental:module /std:c++latest)
endif()

# Issue #280: Ccache does not model C++20 named-module dependencies. The classifier test is always
# present and pins the fail-closed response-file parser. The integration test needs real ccache and
# Clang's explicit BMI paths; the Linux Clang workflow installs ccache so this negative layout-change
# case is continuously exercised rather than left as a local-only reproduction.
add_test(NAME build.cache.classifier
    COMMAND ${CMAKE_COMMAND}
        -DSOURCE_DIR=${CMAKE_SOURCE_DIR}
        -DBINARY_DIR=${CMAKE_CURRENT_BINARY_DIR}
        -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/CompilerCacheClassifierTest.cmake)
set_tests_properties(build.cache.classifier PROPERTIES LABELS "build")

# cppmcache caches module consumers on every compiler, so the check follows it everywhere; ccache
# only does so through the launcher's Clang path.
if(MDUX_CACHE_KIND STREQUAL "cppmcache" OR
   (CMAKE_CXX_COMPILER_ID STREQUAL "Clang" AND
    MDUX_CACHE_KIND STREQUAL "ccache" AND
    MDUX_CACHE_CAN_HASH_BMIS))
    # The TIMEOUT is a guard against a hang, not a budget: on the pull request that brought the
    # test to every compiler (#392), it took 1.4-3.7 s with MSVC, 1.7 s with GCC 16, 1.9 s with
    # Clang 23 on Linux and 6.0 s on macOS, two configures and four builds included.
    add_test(NAME build.cache.namedModuleIntegrity
        COMMAND ${CMAKE_COMMAND}
            -DSOURCE_DIR=${CMAKE_SOURCE_DIR}
            -DBINARY_DIR=${CMAKE_CURRENT_BINARY_DIR}
            -DCXX_COMPILER=${CMAKE_CXX_COMPILER}
            -DGENERATOR=${CMAKE_GENERATOR}
            -DCACHE_BINARY=${MDUX_CACHE_BINARY}
            -DCACHE_KIND=${MDUX_CACHE_KIND}
            "-DCXX_FLAGS=${CMAKE_CXX_FLAGS}"
            "-DEXE_LINKER_FLAGS=${CMAKE_EXE_LINKER_FLAGS}"
            -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/CompilerCacheIntegrityTest.cmake)
    set_tests_properties(build.cache.namedModuleIntegrity PROPERTIES LABELS "build" TIMEOUT 120)
else()
    message(STATUS
        "build.cache.namedModuleIntegrity not registered: it requires cppmcache, or Clang and ccache 4.8+; "
        "build.cache.classifier still verifies fail-closed module-map handling")
endif()

# Governed-zone module tests. Deliberately links MduX::Core only, not MduX::MduX -
# this is itself a check that the governed modules are usable without pulling in
# Vulkan (see ADR-004).
add_executable(core_tests
    core/CoreTests.cpp
)

target_link_libraries(core_tests PRIVATE mdux_test_framework MduX::Core)
target_include_directories(core_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

set_target_properties(core_tests
    PROPERTIES
        CXX_STANDARD 23
        CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS OFF
)

if(TARGET __CMAKE::CXX23)
    set_target_properties(core_tests PROPERTIES CXX_MODULE_STD ON)
endif()

if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    target_compile_options(core_tests PRIVATE /experimental:module)
    target_compile_options(core_tests PRIVATE /std:c++latest)
endif()

mdux_discover_tests(core_tests)

# Evidence-kernel and governance tests (ADR-007, issues #34-35). Links MduX::Core only, for the
# same reason core_tests does: both are governed modules, so a test that needed MduX::MduX to
# build them would mean the trust-zone boundary had been crossed somewhere.
add_executable(evidence_tests
    evidence/EvidenceTestMain.cpp
    evidence/DigestTests.cpp
    evidence/JsonTests.cpp
    evidence/ReportTests.cpp
    governance/JustificationTests.cpp
    governance/ComplianceProgramTests.cpp
    governance/ComplianceTests.cpp
)

target_link_libraries(evidence_tests PRIVATE mdux_test_framework MduX::Core)
target_include_directories(evidence_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

set_target_properties(evidence_tests
    PROPERTIES
        CXX_STANDARD 23
        CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS OFF
)

if(TARGET __CMAKE::CXX23)
    set_target_properties(evidence_tests PROPERTIES CXX_MODULE_STD ON)
endif()

if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    target_compile_options(evidence_tests PRIVATE /experimental:module)
    target_compile_options(evidence_tests PRIVATE /std:c++latest)
endif()

mdux_discover_tests(evidence_tests)

# Host-tools tests (ADR-004 host-tools zone). Links MduX::ToolsCommon, which is deliberately not
# a governed target - these tests exercise code permitted to throw (ADR-005).
add_executable(tools_tests
    tools/ToolsTestMain.cpp
    tools/TomlTests.cpp
)

target_link_libraries(tools_tests PRIVATE mdux_test_framework MduX::ToolsCommon)
target_include_directories(tools_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

set_target_properties(tools_tests
    PROPERTIES
        CXX_STANDARD 23
        CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS OFF
)

if(TARGET __CMAKE::CXX23)
    set_target_properties(tools_tests PROPERTIES CXX_MODULE_STD ON)
endif()

if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    target_compile_options(tools_tests PRIVATE /experimental:module)
    target_compile_options(tools_tests PRIVATE /std:c++latest)
endif()

mdux_discover_tests(tools_tests)

# Shader schema, baker and emitter (issues #119, #141)
#
# Links MduX::ShaderBakeLib rather than the executable, so the scenarios drive run()/write()/verify()
# as calls. Spawning mdux-shaderbake per case would make a failing assertion report only that an
# exit status was wrong, which is the least useful thing it could say. The whole suite converted to
# SpecLab (issue #141), so this is a spec target rather than an MduXTest one.
add_executable(shader_spec
    shader/ShaderSpecMain.cpp
    shader/SchemaTests.cpp
    shader/SpirvTests.cpp
    shader/ShaderBakeTests.cpp
    shader/UiPackageTests.cpp
    shader/CommittedPackageTests.cpp
    shader/EmitTests.cpp
    shader/GeneratedTests.cpp
    shader/GeneratedModuleConsumer.cpp
    shader/GeneratedHeaderConsumer.cpp
)

# The generated module joins a file set; the generated header is reached through the include
# directory. Both are build-tree paths (issue #121) - nothing generated is committed.
#
# Compiling both forms in one binary is #121's acceptance criterion, not incidental. It works
# because the module form is attached to a named module and the header form is not, so they are
# distinct entities that can coexist; GeneratedTests then asserts they describe the same bytes and
# the same contract.
#
# The generated module needs its own named file set: the default CXX_MODULES set's base directory
# is this source directory, and a generated module lives in the build tree.
target_sources(shader_spec
    PRIVATE
        FILE_SET generated_modules
            TYPE CXX_MODULES
            BASE_DIRS ${MDUX_GENERATED_SHADER_DIR}
            FILES ${MDUX_UI_SHADER_MODULE}
)
add_dependencies(shader_spec emit-shader-mdux-ui)
target_link_libraries(shader_spec PRIVATE MduX::ShaderBakeLib speclab::speclab)
target_include_directories(shader_spec PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${MDUX_GENERATED_SHADER_DIR}
)

# UiPackageTests reads the committed artifact under generated/, which is a fixed location in the
# source tree rather than anything the build produces. It reads only; the source-tree-cleanliness
# gate in CI stays satisfied.
target_compile_definitions(shader_spec PRIVATE MDUX_REPO_ROOT="${CMAKE_SOURCE_DIR}")

# The build's own answers for mdux_shader_identifier(), written where GeneratedTests can read them
# and compare against identifierFor() in the C++ emitter.
#
# Both halves have to be *executed* for this to mean anything. GeneratedTests previously asserted
# identifierFor()'s behaviour and called that "kept in step with cmake/MduXShaderEmit.cmake" - but
# a C++ assertion cannot observe the CMake regex, so the two drifted: the CMake side never applied
# the leading-underscore rule for ids beginning with a digit, and would have looked for `2d.cppm`
# while the emitter wrote `_2d.cppm`.
set(mdux_identifier_parity_ids "mdux-ui" "a.b-c" "plain" "2d" "3d" "already_fine" "a b" "ui.v2")
set(mdux_identifier_parity_lines "")
foreach(mdux_identifier_parity_id IN LISTS mdux_identifier_parity_ids)
    mdux_shader_identifier(mdux_identifier_parity_value "${mdux_identifier_parity_id}")
    string(APPEND mdux_identifier_parity_lines
           "${mdux_identifier_parity_id}\t${mdux_identifier_parity_value}\n")
endforeach()
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/shader_identifier_parity.tsv"
     "${mdux_identifier_parity_lines}")
target_compile_definitions(shader_spec PRIVATE
    MDUX_IDENTIFIER_PARITY_FILE="${CMAKE_CURRENT_BINARY_DIR}/shader_identifier_parity.tsv")

set_target_properties(shader_spec
    PROPERTIES
        CXX_STANDARD 23
        CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS OFF
)

if(TARGET __CMAKE::CXX23)
    set_target_properties(shader_spec PROPERTIES CXX_MODULE_STD ON)
endif()

if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    target_compile_options(shader_spec PRIVATE /experimental:module /std:c++latest)
endif()

mdux_discover_tests(shader_spec)

# Governed fixed-budget draw types (issue #123), Wave 3 conversion (issue #141)
#
# Links MduX::Core only, deliberately. mdux.draw contains no Vulkan handle and no device concept,
# so a scenario that needed MduX::MduX to build it would mean the trust-zone boundary had moved -
# which is the property #125's headless verification and #126's pixel test both rest on. The whole
# suite converted to SpecLab, so this is a spec target rather than an MduXTest one.
add_executable(draw_spec
    draw/DrawSpecMain.cpp
    draw/DrawTests.cpp
    draw/PrimitiveTests.cpp
)

target_link_libraries(draw_spec PRIVATE MduX::Core speclab::speclab)
target_include_directories(draw_spec PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

set_target_properties(draw_spec
    PROPERTIES
        CXX_STANDARD 23
        CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS OFF
)

if(TARGET __CMAKE::CXX23)
    set_target_properties(draw_spec PROPERTIES CXX_MODULE_STD ON)
endif()

if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    target_compile_options(draw_spec PRIVATE /experimental:module /std:c++latest)
endif()

mdux_discover_tests(draw_spec)

# Adapter-zone Vulkan renderer (issue #124)
#
# Links MduX::MduX, so this suite sees Vulkan where draw_spec deliberately does not. Only the
# device-free half of the renderer is covered here - create()'s validation runs before the first
# Vulkan call, so it is testable with no ICD present, which is what CI currently has. The device
# path lands with #125's headless harness.
add_executable(render_tests
    render/RenderTestMain.cpp
    render/VulkanRendererTests.cpp
)

target_link_libraries(render_tests PRIVATE mdux_test_framework MduX::MduX)
target_include_directories(render_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

set_target_properties(render_tests
    PROPERTIES
        CXX_STANDARD 23
        CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS OFF
)

if(TARGET __CMAKE::CXX23)
    set_target_properties(render_tests PROPERTIES CXX_MODULE_STD ON)
endif()

if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    target_compile_options(render_tests PRIVATE /experimental:module)
    target_compile_options(render_tests PRIVATE /std:c++latest)
endif()

mdux_discover_tests(render_tests)

# Headless offscreen rendering and readback (issue #125)
#
# Separate from render_tests because this suite needs a real Vulkan device where that one
# deliberately needs none. It consumes the generated shader module, so it depends on the emitter
# the same way shader_spec does.
#
# SKIP_RETURN_CODE 77 is the point: with no loader, no ICD or no device the binary exits 77 and
# CTest reports Skipped, which is a distinct outcome from passing. A contributor without Vulkan
# sees neither a red test they cannot act on nor a green one that ran nothing.
add_executable(offscreen_tests
    render/OffscreenTestMain.cpp
    render/OffscreenTests.cpp
    render/PixelTests.cpp
    render/PrimitivePixelTests.cpp
    render/TextPixelTests.cpp
    render/ScreenPixelTests.cpp
)

target_sources(offscreen_tests
    PRIVATE
        FILE_SET generated_modules
            TYPE CXX_MODULES
            BASE_DIRS ${MDUX_GENERATED_SHADER_DIR}
            FILES ${MDUX_UI_SHADER_MODULE}
        # The emitted screen joins its own file set, because its base directory is the screen output
        # directory rather than the shader one. ScreenPixelTests (#201) links it: the last link in
        # the chain from an authored .medui file to a compared pixel.
        FILE_SET generated_screen_modules
            TYPE CXX_MODULES
            BASE_DIRS ${MDUX_GENERATED_SCREEN_DIR}
            FILES ${MDUX_ENDOSCOPE_SCREEN_MODULE}
)
add_dependencies(offscreen_tests emit-shader-mdux-ui emit-screen-endoscope-monitor)

# ScreenPixelTests reads the committed golden sidecar under generated/, a fixed location in the
# source tree rather than anything the build produces. It reads only; the source-tree-cleanliness
# gate in CI stays satisfied.
target_compile_definitions(offscreen_tests PRIVATE MDUX_REPO_ROOT="${CMAKE_SOURCE_DIR}")
target_link_libraries(offscreen_tests PRIVATE mdux_test_framework MduX::MduX)
target_include_directories(offscreen_tests PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${MDUX_GENERATED_SHADER_DIR}
    ${MDUX_GENERATED_SCREEN_DIR}
)

set_target_properties(offscreen_tests
    PROPERTIES
        CXX_STANDARD 23
        CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS OFF
)

if(TARGET __CMAKE::CXX23)
    set_target_properties(offscreen_tests PROPERTIES CXX_MODULE_STD ON)
endif()

if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    target_compile_options(offscreen_tests PRIVATE /experimental:module)
    target_compile_options(offscreen_tests PRIVATE /std:c++latest)
endif()

# Registered as one test rather than through mdux_discover_tests: discovery runs the binary with
# --list-tests at build time, which on a machine with no device would list nothing and silently
# register no tests at all. One entry that can report Skipped is honest where zero entries is not.
add_test(NAME offscreen_tests COMMAND offscreen_tests)
set_tests_properties(offscreen_tests PROPERTIES LABELS "pixel" SKIP_RETURN_CODE 77)

add_executable(compliance_tests
    ComplianceTestMain.cpp
    TestRegulatoryCompliance.cpp
)

target_link_libraries(compliance_tests PRIVATE mdux_test_framework MduX::MduX)
target_include_directories(compliance_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

set_target_properties(compliance_tests
    PROPERTIES
        CXX_STANDARD 23
        CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS OFF
)

# Only set CXX_MODULE_STD if __CMAKE::CXX23 target is available
if(TARGET __CMAKE::CXX23)
    set_target_properties(compliance_tests PROPERTIES CXX_MODULE_STD ON)
endif()

# MSVC-specific configuration for import std support
if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    target_compile_options(compliance_tests PRIVATE /experimental:module)
    target_compile_options(compliance_tests PRIVATE /std:c++latest)
endif()

mdux_discover_tests(compliance_tests)

# Vulkan SC specific tests
add_executable(vulkansc_memory_tests
    vulkansc/MemoryPoolManagerTests.cpp
)

target_link_libraries(vulkansc_memory_tests PRIVATE mdux_test_framework MduX::MduX)
target_include_directories(vulkansc_memory_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

set_target_properties(vulkansc_memory_tests
    PROPERTIES
        CXX_STANDARD 23
        CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS OFF
)

# Only set CXX_MODULE_STD if __CMAKE::CXX23 target is available
if(TARGET __CMAKE::CXX23)
    set_target_properties(vulkansc_memory_tests PROPERTIES CXX_MODULE_STD ON)
endif()

# MSVC-specific configuration for import std support
if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    target_compile_options(vulkansc_memory_tests PRIVATE /experimental:module)
    target_compile_options(vulkansc_memory_tests PRIVATE /std:c++latest)
endif()

# Work around a GCC internal compiler error in this specific translation unit at
# optimization levels above -O0 (GIMPLE ealias pass, "internal compiler error: in
# nonnull_arg_p, at tree.cc"). Reproduced deterministically on both GCC 15.2.0 and
# GCC 16 with C++23 modules + import std + <vulkan/vulkan.h>; -O1/-O2/-O3/-Og all
# trigger it, -O0 does not. -fno-tree-pta and dropping -Wformat=2 do not help. See
# issue #48 for the investigation. A later -O flag wins on GCC's command line, so
# this override is safe to append regardless of CMAKE_BUILD_TYPE.
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    target_compile_options(vulkansc_memory_tests PRIVATE -O0)
endif()

mdux_discover_tests(vulkansc_memory_tests)

# Vulkan SC device object tests
add_executable(vulkansc_object_tests
    vulkansc/DeviceObjectManagerTests.cpp
)

target_link_libraries(vulkansc_object_tests PRIVATE mdux_test_framework MduX::MduX)
target_include_directories(vulkansc_object_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

set_target_properties(vulkansc_object_tests
    PROPERTIES
        CXX_STANDARD 23
        CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS OFF
)

# Only set CXX_MODULE_STD if __CMAKE::CXX23 target is available
if(TARGET __CMAKE::CXX23)
    set_target_properties(vulkansc_object_tests PROPERTIES CXX_MODULE_STD ON)
endif()

# MSVC-specific configuration for import std support
if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    target_compile_options(vulkansc_object_tests PRIVATE /experimental:module)
    target_compile_options(vulkansc_object_tests PRIVATE /std:c++latest)
endif()

mdux_discover_tests(vulkansc_object_tests)

# ---------------------------------------------------------------------------
# SpecLab BDD specs
# ---------------------------------------------------------------------------
#
# SpecLab (https://github.com/Compliatory/SpecLab) provides Given/When/Then without macros,
# via `import speclab;`. It is a test-only dependency: no library target links it, and
# mdux_verify_trust_zones() would fail the configure step if a governed target ever did.
#
# It is also the reason this project's GCC floor is 16. GCC 15 cannot build SpecLab at all -
# reading a named module that transitively re-exports parts of `std` fails with "failed to load
# pendings for 'std::_Sp_counted_ptr_inplace'", a defect in GCC's own std BMI.
# Pinned to a commit, not to a tag or a branch. A moving ref would mean the test framework under a
# medical device library could change between two builds of the same MduX commit - the same
# reproducibility argument ADR-007 makes about baked artifacts. Bump this deliberately, in a
# reviewable diff.
#
# The commit is SpecLab v0.4.0. Pinned by SHA and not by the tag name, and the reason is not
# theoretical: SpecLab's v0.1.0 tag was published on ea7f2e363 and moved within the hour to
# 37b51fcec (ambroise-leclerc/SpecLab#18). A reference that can change under a frozen MduX commit
# is a moving reference whatever it is called, and ADR-007's reproducibility argument does not
# distinguish between a branch and a retagged release. Upstream has since adopted an
# immutable-tag rule (its CHANGELOG.md), but the pin does not rely on it.
#
# v0.1.1 is what removed this repository's SpecLab patch (#356). v0.1.0 only knew CMake 4.0-4.2's
# `import std` gate, so cmake/patches/speclab-cmake-4.3.patch was applied on top of it; v0.1.1
# selects the gate per CMake series (4.0-4.4). It also stopped SpecLab's build from reaching into
# this one: it included its cmake/ helpers by name, so seven of MduX's own same-named helpers ran
# in their place - which is how MduX's configure_medical_compliance() stamped
# MDUX_VERSION_*=0.1.0 onto the spec targets - and it linked its warnings and definitions PUBLIC.
#
# v0.1.2 rather than v0.1.1: v0.1.1 stopped passing -fsanitize to importers of its modules, so in
# the ASan+UBSan job the spec targets were compiled uninstrumented while importing instrumented
# SpecLab modules, and GCC 16 hit an internal compiler error (expand_UBSAN_NULL).
# v0.1.2 (ambroise-leclerc/SpecLab#23) makes -fsanitize PUBLIC on speclab, which restores the
# instrumentation the spec targets had with v0.1.0. That instrumentation still comes from SpecLab
# rather than from MduX; #360 tracks making MduX's own sanitizer coverage explicit.
#
# v0.2.0 (#361, ambroise-leclerc/SpecLab#28) provides the scenario registry, the --list-tests /
# --run= runner and Checks that tests/framework/SpecLabBridge.hpp used to implement, with the same
# contract and output; the bridge now forwards to them.
#
# v0.3.0 (#363, ambroise-leclerc/SpecLab#30) makes the Requirement/Feature/IEC62304Process builders
# run their tests instead of returning an empty result list, and locks the requirement registry
# (checked by an upstream ThreadSanitizer leg). No suite here uses those builders, so the bump is
# routine; the registry lock is what reaches this repository, through TestSuite.
#
# v0.4.0 (#365, ambroise-leclerc/SpecLab#33) makes `speclab::Test<State>(id)` its own overload,
# building the shared state in place instead of materialising and moving a default-constructed
# value. A state that is neither copyable nor movable - the shader specs' `TempDir`, which removes
# its directory in the destructor and so deletes its copy constructor - could not be used before;
# the shader specs now use this overload for exactly that state. Source
# compatibility is not total: `Test<State>` is now an overload set, so naming it without calling
# it (`&speclab::Test<S>`) no longer deduces. Nothing here does that.
#
# Read the tag name as documentation and the SHA as the pin. To bump, resolve the new tag to its
# commit and change both, in a reviewable diff.
#
# That release is also what makes MduX's own gcc:16.1.0 pin (#206) coherent rather than a
# workaround. SpecLab hit the same GCC 16.2 BMI corruption in its own CI
# (ambroise-leclerc/SpecLab#15), diagnosed
# it the same way, and pinned identically; its CMakeLists now enforces GCC 16.1+. A future working
# 16.2.x bump is tracked upstream as ambroise-leclerc/SpecLab#17, and this repository's #205
# follow-up depends on it. Upstream issue numbers are written in full: a bare #15 or #17 here names
# MduX's .medui compiler and Content components epics, which is a confusing thing to mean by
# accident in a comment about a different repository.
CPMAddPackage(
    NAME SpecLab
    GITHUB_REPOSITORY Compliatory/SpecLab
    # SpecLab v0.4.0
    GIT_TAG d85c1f74d95a25b2bf2733316149ba7936ed7df6
    OPTIONS
        "SPECLAB_BUILD_TESTS OFF"
        "SPECLAB_BUILD_EXAMPLES OFF"
        "ENABLE_CACHE OFF"
)

# The bridge's own coverage. Deliberately a separate binary from the converted suites: if the
# integration breaks, this fails with a name that says so rather than looking like a draw-list bug.
add_executable(bridge_spec
    spec/BridgeSpec.cpp
)

target_link_libraries(bridge_spec PRIVATE MduX::Core speclab::speclab)
target_include_directories(bridge_spec PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

set_target_properties(bridge_spec
    PROPERTIES
        CXX_STANDARD 23
        CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS OFF
)

if(TARGET __CMAKE::CXX23)
    set_target_properties(bridge_spec PROPERTIES CXX_MODULE_STD ON)
endif()

if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    target_compile_options(bridge_spec PRIVATE /experimental:module /std:c++latest)
endif()

mdux_discover_tests(bridge_spec)

# Wave 3 conversions (issue #141) - the host-tools CLI suite. Links MduX::ToolsCommon, the same
# host-tools-zone target tools_tests links: a SpecLab binary is still a test, not a governed or
# library target.
add_executable(tools_spec
    tools/ToolsSpecMain.cpp
    tools/CliTests.cpp
)

target_link_libraries(tools_spec PRIVATE MduX::ToolsCommon speclab::speclab)
target_include_directories(tools_spec PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

set_target_properties(tools_spec
    PROPERTIES
        CXX_STANDARD 23
        CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS OFF
)

if(TARGET __CMAKE::CXX23)
    set_target_properties(tools_spec PROPERTIES CXX_MODULE_STD ON)
endif()

if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    target_compile_options(tools_spec PRIVATE /experimental:module /std:c++latest)
endif()

mdux_discover_tests(tools_spec)

# Zero-SOUP ML inference (epic #18, ADR-008)
#
# Links MduX::Core only. The schema, kernels and runtime are governed modules by design - a
# scenario that needed MduX::MduX to build one would mean the trust-zone boundary had moved, and
# the whole zero-SOUP argument rests on the ML subsystem reaching nothing but std.
add_executable(ml_spec
    ml/MlSpecMain.cpp
    ml/SchemaTests.cpp
    ml/KernelTests.cpp
    ml/DeterminismTests.cpp
    ml/RuntimeTests.cpp
    ml/GeneratedModelTests.cpp
    ml/GeneratedModelModuleConsumer.cpp
    ml/GeneratedModelHeaderConsumer.cpp
)

# Both generated forms are compiled into this one binary. The module joins a build-tree file set;
# the header is reached through the generated include directory. The target still links Core only,
# so package consumption cannot acquire the host-tools parser transitively.
target_sources(ml_spec
    PRIVATE
        FILE_SET generated_model_modules
            TYPE CXX_MODULES
            BASE_DIRS ${MDUX_GENERATED_MODEL_DIR}
            FILES ${MDUX_ECG_MODEL_MODULE}
)
add_dependencies(ml_spec emit-model-ecg-demo)

target_link_libraries(ml_spec PRIVATE MduX::Core speclab::speclab)
target_include_directories(ml_spec PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${MDUX_GENERATED_MODEL_DIR}
)

set_target_properties(ml_spec
    PROPERTIES
        CXX_STANDARD 23
        CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS OFF
)

if(TARGET __CMAKE::CXX23)
    set_target_properties(ml_spec PROPERTIES CXX_MODULE_STD ON)
endif()

if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    target_compile_options(ml_spec PRIVATE /experimental:module /std:c++latest)
endif()

mdux_discover_tests(ml_spec)

# Text pipeline schema (epic #14, issue #157, ADR-010)
#
# Links MduX::Core only. mdux.text.schema is governed and contains no Vulkan handle, so a
# scenario that needed MduX::MduX to build it would mean the trust-zone boundary had moved -
# the same standing evidence shader_spec, draw_spec and ml_spec give. The suite covers the
# governed half of the text pipeline: the schema (#157), the font schema (#161) and the coverage
# draw path (#162). The host-only halves - the TrueType parser (#158), the rasteriser (#159) and
# the atlas font baker (#160) - are covered by text_tools_spec instead.
# Font schema suite (issue #161)
#
# Its own executable rather than cases inside text_spec, because a font package and a text package
# are different shapes with different rules, and a failure should name which schema rejected the
# input. Links MduX::Core only - see FontSpecMain.cpp on why that link line is evidence.
add_executable(font_spec
    font/FontSpecMain.cpp
    font/SchemaTests.cpp
)

target_link_libraries(font_spec PRIVATE MduX::Core speclab::speclab)
target_include_directories(font_spec PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
# The committed-package scenario reads generated/font/dejavu-ui/package.json, so the suite has to
# know where the repository is - the same way shader_spec locates its own artifacts.
target_compile_definitions(font_spec PRIVATE MDUX_REPO_ROOT="${CMAKE_SOURCE_DIR}")

set_target_properties(font_spec
    PROPERTIES
        CXX_STANDARD 23
        CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS OFF
)

if(TARGET __CMAKE::CXX23)
    set_target_properties(font_spec PROPERTIES CXX_MODULE_STD ON)
endif()

if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    target_compile_options(font_spec PRIVATE /experimental:module /std:c++latest)
endif()

mdux_discover_tests(font_spec)

add_executable(text_spec
    text/TextSpecMain.cpp
    text/SchemaTests.cpp
    text/DrawTests.cpp
)

target_link_libraries(text_spec PRIVATE MduX::Core speclab::speclab)
target_include_directories(text_spec PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

set_target_properties(text_spec
    PROPERTIES
        CXX_STANDARD 23
        CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS OFF
)

if(TARGET __CMAKE::CXX23)
    set_target_properties(text_spec PROPERTIES CXX_MODULE_STD ON)
endif()

if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    target_compile_options(text_spec PRIVATE /experimental:module /std:c++latest)
endif()

mdux_discover_tests(text_spec)

# Text baker host-tools suite (issue #157)
#
# Links MduX::TextBakeLib, the host-tools-zone target. Deliberately separate from text_spec, which
# links MduX::Core only - keeping the two apart is what preserves text_spec's standing evidence
# that the governed `mdux.text.schema` reaches nothing but std. The cases mirror the pattern
# `ml_tools_spec` and `shader_spec` follow: drive `parseRecipe()` / `run()` / `write()` / `verify()`
# as calls so a failing assertion names the diagnostic code that failed rather than only an exit
# status from a spawned process.
#
# RasterTests.cpp lives here rather than in text_spec since #116, because `mdux.text.raster` moved
# to the host-tools zone. Moving the test with the module is not bookkeeping: text_spec links
# MduX::Core alone, and that link line *is* the standing evidence above. Leaving raster cases there
# would force MduX::TextBakeLib onto text_spec and destroy the very thing it exists to demonstrate.
add_executable(text_tools_spec
    text/TextToolsSpecMain.cpp
    text/TextBakeTests.cpp
    text/TruetypeTests.cpp
    text/AtlasPackerTests.cpp
    text/RasterTests.cpp
)

target_link_libraries(text_tools_spec PRIVATE MduX::TextBakeLib speclab::speclab)
target_include_directories(text_tools_spec PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(text_tools_spec PRIVATE MDUX_REPO_ROOT="${CMAKE_SOURCE_DIR}")

set_target_properties(text_tools_spec
    PROPERTIES
        CXX_STANDARD 23
        CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS OFF
)

if(TARGET __CMAKE::CXX23)
    set_target_properties(text_tools_spec PROPERTIES CXX_MODULE_STD ON)
endif()

if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    target_compile_options(text_tools_spec PRIVATE /experimental:module /std:c++latest)
endif()

mdux_discover_tests(text_tools_spec)

# Governed image schema and host-only QOI baker stay in separate executables so the Core-only link
# remains standing evidence that the decoder never enters the device runtime.
add_executable(image_spec image/ImageSpecMain.cpp image/SchemaTests.cpp)
target_link_libraries(image_spec PRIVATE MduX::Core speclab::speclab)
target_include_directories(image_spec PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
set_target_properties(image_spec PROPERTIES CXX_STANDARD 23 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
if(TARGET __CMAKE::CXX23)
    set_target_properties(image_spec PROPERTIES CXX_MODULE_STD ON)
endif()
if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    target_compile_options(image_spec PRIVATE /experimental:module /std:c++latest)
endif()
mdux_discover_tests(image_spec)

add_executable(image_tools_spec image/ImageToolsSpecMain.cpp image/QoiTests.cpp image/ImageBakeTests.cpp)
target_link_libraries(image_tools_spec PRIVATE MduX::ImageBakeLib speclab::speclab)
target_include_directories(image_tools_spec PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(image_tools_spec PRIVATE MDUX_REPO_ROOT="${CMAKE_SOURCE_DIR}")
set_target_properties(image_tools_spec PROPERTIES CXX_STANDARD 23 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
if(TARGET __CMAKE::CXX23)
    set_target_properties(image_tools_spec PROPERTIES CXX_MODULE_STD ON)
endif()
if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    target_compile_options(image_tools_spec PRIVATE /experimental:module /std:c++latest)
endif()
mdux_discover_tests(image_tools_spec)

# Governed compiled-screen schema (issue #197)
#
# Links MduX::Core only, and deliberately not MduX::MeduiLib. `mdux.medui.schema` is the one type a
# device holds, so a scenario that needed the parser or the solver to build one would mean the
# trust-zone boundary had moved - the same argument that keeps ml_spec apart from ml_tools_spec.
#
# The file's centre of gravity is a namespace-scope static_assert rather than a scenario: ADR-012
# decision 3 puts `static_assert(package.validate().has_value())` in every generated screen, so
# compile-time validation is a promise the device build depends on, and one no runtime test can
# make on its behalf.
# The emitted C++ for the test corpus screen (#197). Build-tree only, never committed - see
# cmake/MduXScreenEmit.cmake. The package it renders is a fixture rather than an artifact under
# generated/, because no screen is baked there until #198 registers one; the byte-comparison that
# keeps the fixture honest is `medui-screen-emit-fixture-is-current` in medui_tools_spec, which
# recompiles the source and compares.
include(${CMAKE_SOURCE_DIR}/cmake/MduXScreenEmit.cmake)
mdux_emit_screen_package(
    ID every-component
    PACKAGE tests/medui/fixtures/every-component-package.json
    OUT_MODULE MDUX_EVERY_COMPONENT_SCREEN_MODULE
    OUT_DIR MDUX_GENERATED_SCREEN_DIR
)

# The degenerate screen the schema permits: no nodes, empty budget. Emitted and compiled because an
# empty C array is not valid C++, so this is the case where a screen validate() accepts could not be
# consumed at all - see GeneratedEmptyScreenConsumer.cpp.
mdux_emit_screen_package(
    ID empty-screen
    PACKAGE tests/medui/fixtures/empty-screen-package.json
    OUT_MODULE MDUX_EMPTY_SCREEN_MODULE
)

add_executable(medui_spec
    medui/MeduiSpecMain.cpp
    medui/SchemaTests.cpp
    medui/ButtonTests.cpp
    medui/FieldTests.cpp
    medui/ReadingTests.cpp
    medui/ScreenRuntimeTests.cpp
    medui/StatusTests.cpp
    medui/TraceTests.cpp
    medui/ViewportContractTests.cpp
    medui/InputContractTests.cpp
    medui/GeneratedScreenTests.cpp
    medui/GeneratedScreenModuleConsumer.cpp
    medui/GeneratedScreenHeaderConsumer.cpp
    medui/GeneratedEmptyScreenConsumer.cpp
)

# Compiling both emitted forms in one binary is #197's acceptance criterion, not incidental. It
# works because the module form is attached to a named module and the header form is not, so they
# are distinct entities that can coexist; GeneratedScreenTests then asserts they describe one
# screen. The generated module needs its own named file set, because the default CXX_MODULES set's
# base directory is this source directory and a generated module lives in the build tree.
target_sources(medui_spec
    PRIVATE
        FILE_SET generated_screen_modules
            TYPE CXX_MODULES
            BASE_DIRS ${MDUX_GENERATED_SCREEN_DIR}
            FILES
                ${MDUX_EVERY_COMPONENT_SCREEN_MODULE}
                ${MDUX_EMPTY_SCREEN_MODULE}
)
add_dependencies(medui_spec emit-screen-every-component emit-screen-empty-screen)

# MduX::Core and no host-tools module: a device build reaching a compiled screen through generated
# code links no compiler and parses nothing, and this target linking is the evidence for it.
target_link_libraries(medui_spec PRIVATE MduX::Core speclab::speclab)
target_include_directories(medui_spec PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${MDUX_GENERATED_SCREEN_DIR}
)

set_target_properties(medui_spec
    PROPERTIES
        CXX_STANDARD 23
        CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS OFF
)

if(TARGET __CMAKE::CXX23)
    set_target_properties(medui_spec PROPERTIES CXX_MODULE_STD ON)
endif()

if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    target_compile_options(medui_spec PRIVATE /experimental:module /std:c++latest)
endif()

mdux_discover_tests(medui_spec)

# Rendered-truth verification checks (issue #252)
#
# Links MduX::Core only, and no Vulkan target of any kind. That is the standing evidence for
# ADR-014 decision 1's first consequence: a framebuffer is an array, so the four checks are pure
# functions a scenario can exercise on an image it painted, and they can be built and proved before
# #253's driver exists to render one. A scenario here that needed a GPU would mean they had stopped
# being pure functions over pixels.
#
# GoldenCheckTests covers both `CvCheck`s on synthetic images and, separately,
# `GoldenExpectation::create()` - the dangling golden id and each duplicated field disagreeing with
# its named package node, which ADR-014's ownership table assigns to the verifier rather than to the
# baker's re-derivation. TextCheckTests covers the two mandatory text checks over a node that has no
# golden entry and declared no `position:`, which is the criterion easiest to satisfy by accident.
add_executable(verify_spec
    verify/VerifySpecMain.cpp
    verify/FramebufferTests.cpp
    verify/GoldenCheckTests.cpp
    verify/TextCheckTests.cpp
    verify/RawImageDigestTests.cpp
)

target_link_libraries(verify_spec PRIVATE MduX::Core speclab::speclab)
target_include_directories(verify_spec PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

set_target_properties(verify_spec
    PROPERTIES
        CXX_STANDARD 23
        CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS OFF
)

if(TARGET __CMAKE::CXX23)
    set_target_properties(verify_spec PROPERTIES CXX_MODULE_STD ON)
endif()

if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    target_compile_options(verify_spec PRIVATE /experimental:module /std:c++latest)
endif()

mdux_discover_tests(verify_spec)

# Host-only verification driver (issue #253). Pure planning/CLI policy stays in a normal SpecLab
# executable and calls MduXVerifyUiLib directly. The end-to-end case is separate because it creates
# the production driver's own Vulkan device; 77 means the run could not be made, never that it
# passed. Automatic Linux and macOS legs provide lavapipe and MoltenVK respectively.
add_executable(verify_ui_spec
    verify_ui/VerifyUiSpecMain.cpp
    verify_ui/DriverTests.cpp
    verify_ui/ArtifactTests.cpp
    verify_ui/DiffTests.cpp
    verify_ui/MeduiEvidenceTests.cpp
)
target_link_libraries(verify_ui_spec PRIVATE MduX::VerifyUiLib speclab::speclab)
target_include_directories(verify_ui_spec PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(verify_ui_spec PRIVATE MDUX_REPO_ROOT="${CMAKE_SOURCE_DIR}")
set_target_properties(verify_ui_spec PROPERTIES
    CXX_STANDARD 23
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
)
if(TARGET __CMAKE::CXX23)
    set_target_properties(verify_ui_spec PROPERTIES CXX_MODULE_STD ON)
endif()
if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    # /wd4996: MeduiEvidenceTests.cpp includes CorpusFixture.hpp, which reads MEDUI_CONFORMANCE_DIR
    # and CI through getenv() - the same boundary suppression medui_tools_spec and conformance_spec
    # apply for the same header.
    target_compile_options(verify_ui_spec PRIVATE /experimental:module /std:c++latest /wd4996)
endif()
mdux_discover_tests(verify_ui_spec)

add_executable(verify_ui_pixel_test verify_ui/PixelTestMain.cpp)
target_link_libraries(verify_ui_pixel_test PRIVATE MduX::VerifyUiLib)
target_compile_definitions(verify_ui_pixel_test PRIVATE MDUX_REPO_ROOT="${CMAKE_SOURCE_DIR}")
set_target_properties(verify_ui_pixel_test PROPERTIES
    CXX_STANDARD 23
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
)
if(TARGET __CMAKE::CXX23)
    set_target_properties(verify_ui_pixel_test PROPERTIES CXX_MODULE_STD ON)
endif()
if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    target_compile_options(verify_ui_pixel_test PRIVATE /experimental:module /std:c++latest)
endif()
add_test(NAME verify_ui_pixel_test COMMAND verify_ui_pixel_test)
set_tests_properties(verify_ui_pixel_test PROPERTIES LABELS "pixel" SKIP_RETURN_CODE 77)

# verify_scenario_spec (issue #321, ADR-021) - the dynamic scenario-capture verifier.
#
# Links MduX::VerifyScenarioLib, so it drags the generated screen/shader/scenario modules and the
# embedded committed packages the tool does. Most scenarios are pure - obligation enumeration, the
# fail-closed reconciliation, the artifact writer's refusals, CLI policy - and run everywhere; the
# one real replay ("verify-scenario-committed", label pixel) needs a device, and treats an absent
# one as an infrastructure failure because the bake proved a device existed (cmake/MduXCompileScreen
# .cmake's reasoning). The suite exit status is not 77, so a device that vanished fails rather than
# skips - matching verify.scenario.<id>.
add_executable(verify_scenario_spec
    verify-scenario/ScenarioSpecMain.cpp
    verify-scenario/ScenarioVerifyTests.cpp
)
target_link_libraries(verify_scenario_spec PRIVATE MduX::VerifyScenarioLib speclab::speclab)
target_include_directories(verify_scenario_spec PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(verify_scenario_spec PRIVATE MDUX_REPO_ROOT="${CMAKE_SOURCE_DIR}")
set_target_properties(verify_scenario_spec PROPERTIES
    CXX_STANDARD 23
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
)
if(TARGET __CMAKE::CXX23)
    set_target_properties(verify_scenario_spec PROPERTIES CXX_MODULE_STD ON)
endif()
if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    target_compile_options(verify_scenario_spec PRIVATE /experimental:module /std:c++latest)
endif()
mdux_discover_tests(verify_scenario_spec)

# .medui compiler host-tools suite (issues #191, #192, #193, #194, #195, #196)
#
# Links MduX::MeduiLib. Two groups of scenarios: the diagnostic registry's invariants (#191) -
# completeness, uniqueness, identifier shape, ordering against the retired list, and the envelope
# diagnose() produces - and the lexer and parser (#192), whose rejection cases assert the code and
# the position rather than the message, since #191 published the codes as the contract and
# messages are explicitly rewordable.
#
# TextBudgetTests (#195) builds its own font and text packages rather than reading generated/: the
# widest-approved-translation rule is only checkable when two locales differ by a width the test
# chose. The packages are still validated by the schema modules that own their formats, so the
# measurements are taken from artifacts that would be legal on disk.
#
# GoldenTests (#196) reads tests/medui/fixtures/accepted-goldens.medui, which carries every rule
# ADR-011 fixes for golden references in one screen - including the node that matches both rules and
# must therefore appear exactly once.
#
# CheckTests (#200) drives the single-file checker over the same rejection corpus the parser and
# analyzer suites use by call, so a code that stops surfacing to an author stops a test. Two of its
# scenarios spawn the tool, for the same reason CompileTests has one: nothing at call level shows
# that the executable exits non-zero on a finding and zero on a run whose only output is notes.
#
# CompileTests (#198) drives the compiler driver as calls rather than spawning mdux-meduic: what is
# under test is the order the stages run in, the recipe being complete for the screen it names, and
# the three artifacts a compile produces - none of which an exit status could report on.
#
# EmitTests (#197) covers everything that has to hold before a compiler sees the generated source:
# among them the two ways a valid screen used to become invalid C++ - a name carrying a control
# character the `.medui` lexer decodes, and the empty screen the schema permits, whose node table
# cannot be an empty C array.
# that the committed fixture package is still what compiling its source produces, that both halves of
# the filename rule agree, and that a malformed package is refused rather than rendered. The emitted
# C++ itself is compiled and compared in medui_spec, which links MduX::Core only.
#
# PackageTests (#197) reads tests/medui/fixtures/accepted-every-component.medui, a screen carrying
# all eleven compiled payloads, and round-trips it through canonical JSON. The writer and the reader
# spell each member name separately, so the scenario executes both directions over one screen rather
# than asserting either half - the shape of parity check this repository has got wrong before.
add_executable(medui_tools_spec
    medui/MeduiToolsSpecMain.cpp
    medui/DiagnosticsTests.cpp
    medui/ParserTests.cpp
    medui/SemanticTests.cpp
    medui/LayoutTests.cpp
    medui/ContainerLayoutTests.cpp
    medui/TextBudgetTests.cpp
    medui/GoldenTests.cpp
    medui/PackageTests.cpp
    medui/EmitTests.cpp
    medui/CompileTests.cpp
    medui/CheckTests.cpp
    medui/GrammarTests.cpp
    medui/SchemaSubsetTests.cpp
    medui/SharedConformanceTests.cpp
    medui/SerializeTests.cpp
    medui/DocumentTests.cpp
)

target_link_libraries(medui_tools_spec PRIVATE MduX::MeduiLib speclab::speclab)
target_include_directories(medui_tools_spec PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
# The parser scenarios read tests/medui/fixtures/*.medui, which are real files an author could
# open rather than string literals - #200's mdux-medui-check will be pointed at the same corpus,
# and a fixture that exists only inside a test cannot be reused by the tool that checks files.
target_compile_definitions(medui_tools_spec PRIVATE MDUX_REPO_ROOT="${CMAKE_SOURCE_DIR}")

# One scenario spawns the compiler rather than calling into it: `medui-compile-cli` is the only place
# that can show main() rendering a diagnostic envelope and returning a status, rather than letting an
# exception reach the terminate handler - which is the behaviour an author meets first when a recipe
# is wrong. Everything else in this suite drives the calls, because a failing assertion then says
# what was wrong instead of what the exit status was.
add_dependencies(medui_tools_spec mdux-meduic mdux-medui-check)
target_compile_definitions(medui_tools_spec PRIVATE
    MDUX_MEDUIC_PATH="$<TARGET_FILE:mdux-meduic>"
    MDUX_MEDUI_CHECK_PATH="$<TARGET_FILE:mdux-medui-check>")

# The build's own answers for mdux_screen_identifier(), written where EmitTests can read them and
# compare against identifierForScreen() in the C++ emitter. Both halves are executed, for the reason
# the shader pair had to learn: a C++ assertion cannot observe a CMake regex, so asserting one half
# and calling it consistent with the other let the two drift on the leading-digit rule.
# Keywords are in the list because they are legal package slugs: `class` and `module` map to
# identifiers a compiler rejects unless the rule prefixes them, and both implementations agreed on
# that invalid answer until the prefix landed.
set(mdux_screen_identifier_ids
    "every-component" "empty-screen" "neurosense-500" "plain" "2d" "a.b-c" "already_fine" "ui.v2"
    "class" "namespace" "module" "import" "int")
set(mdux_screen_identifier_lines "")
foreach(mdux_screen_identifier_id IN LISTS mdux_screen_identifier_ids)
    mdux_screen_identifier(mdux_screen_identifier_value "${mdux_screen_identifier_id}")
    string(APPEND mdux_screen_identifier_lines "${mdux_screen_identifier_id}\t${mdux_screen_identifier_value}\n")
endforeach()
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/screen_identifier_parity.tsv" "${mdux_screen_identifier_lines}")
target_compile_definitions(medui_tools_spec PRIVATE
    MDUX_SCREEN_IDENTIFIER_PARITY_FILE="${CMAKE_CURRENT_BINARY_DIR}/screen_identifier_parity.tsv")

set_target_properties(medui_tools_spec
    PROPERTIES
        CXX_STANDARD 23
        CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS OFF
)

if(TARGET __CMAKE::CXX23)
    set_target_properties(medui_tools_spec PROPERTIES CXX_MODULE_STD ON)
endif()

if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    # SharedConformanceTests uses getenv() only to read CI configuration. Suppress MSVC's
    # blanket deprecation warning for that test at the target boundary instead of adding
    # compiler-control macros and pragmas to the C++ source.
    target_compile_options(medui_tools_spec PRIVATE /experimental:module /std:c++latest /wd4996)
endif()

mdux_discover_tests(medui_tools_spec)

# Shared MedUI observation-profile conformance (#314 Stage B).
#
# Runs MedUI's `MEDUI-PROFILE-RENDERED` vectors and `conformance/contracts` manifest cases from the
# pinned checkout named by `medui-conformance.toml`. Links MduX::ToolsCommon for the TOML/JSON
# readers and, through MduX::Core, `mdux.verify`'s exported rendered-check arithmetic - no Vulkan and
# no compiler, so it is kept out of both verify_spec (needs a framebuffer) and medui_tools_spec
# (links the compiler). `tests/conformance/CorpusFixture.hpp` is shared with medui_tools_spec's
# SharedConformanceTests. The `conformance` label is what the per-leg `ctest -L conformance` step
# selects on; the suite also runs as part of the full `ctest`.
add_executable(conformance_spec
    conformance/ConformanceSpecMain.cpp
    conformance/RenderedCheckTests.cpp
    conformance/EvidenceVectorTests.cpp
    conformance/ManifestContractTests.cpp
    conformance/EvidenceContractTests.cpp
)

target_link_libraries(conformance_spec PRIVATE MduX::ToolsCommon speclab::speclab)
target_include_directories(conformance_spec PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
# RenderedCheckTests reads its negative fixtures from tests/conformance/fixtures/, committed .json
# vectors an author can open, the same rationale as the parser fixture corpus.
target_compile_definitions(conformance_spec PRIVATE MDUX_REPO_ROOT="${CMAKE_SOURCE_DIR}")

set_target_properties(conformance_spec
    PROPERTIES
        CXX_STANDARD 23
        CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS OFF
)

if(TARGET __CMAKE::CXX23)
    set_target_properties(conformance_spec PROPERTIES CXX_MODULE_STD ON)
endif()

if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    # CorpusFixture.hpp reads MEDUI_CONFORMANCE_DIR and CI through getenv(); suppress MSVC's blanket
    # deprecation at the target boundary, as medui_tools_spec does for the same reason.
    target_compile_options(conformance_spec PRIVATE /experimental:module /std:c++latest /wd4996)
endif()

mdux_discover_tests(conformance_spec)

# mdux_compile_screen()'s recipe reading (issue #198)
#
# Script-mode CMake, because what is under test is a pure function of the recipe text: which
# `[package]` keys the wrapper extracts, and whether it refuses a registration that names a different
# screen than the recipe compiles. Configuring a fixture project to reach the same two functions
# would be slower and would report a failure two layers from its cause.
#
# The negative cases match the message rather than the exit status, following
# governed.noThrow.symbolScan.negative - and, as that test's comment records, PASS_REGULAR_EXPRESSION
# must not be combined with WILL_FAIL, which would invert the verdict. A bare "it failed" would be
# satisfied by a typo in the script.
foreach(mdux_screen_recipe_case scoped identity-accepts committed)
    add_test(NAME "screen.recipe.${mdux_screen_recipe_case}"
        COMMAND ${CMAKE_COMMAND} -DCASE=${mdux_screen_recipe_case}
                -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/CompileScreenRecipeTest.cmake")
endforeach()

add_test(NAME "screen.recipe.identity"
    COMMAND ${CMAKE_COMMAND} -DCASE=identity
            -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/CompileScreenRecipeTest.cmake")
# Short fragments, on purpose: CMake wraps the text of a FATAL_ERROR to its own width, so a regex
# spanning two clauses can straddle the line break it inserts. This one did - the message was right
# and the test failed anyway - which is worth one line here to save the next person the same hunt.
set_tests_properties("screen.recipe.identity" PROPERTIES
    PASS_REGULAR_EXPRESSION "declares id 'real-screen'")

add_test(NAME "screen.recipe.ambiguous"
    COMMAND ${CMAKE_COMMAND} -DCASE=ambiguous
            -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/CompileScreenRecipeTest.cmake")
set_tests_properties("screen.recipe.ambiguous" PROPERTIES
    PASS_REGULAR_EXPRESSION "declares .source. 2 times")

add_test(NAME "screen.recipe.missing"
    COMMAND ${CMAKE_COMMAND} -DCASE=missing
            -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/CompileScreenRecipeTest.cmake")
set_tests_properties("screen.recipe.missing" PROPERTIES
    PASS_REGULAR_EXPRESSION "has no .source")

# ML host-tools suite (issue #60)
#
# Links MduX::MlBakeLib, the host-tools-zone target. Deliberately separate from ml_spec, which
# links MduX::Core only - keeping the two apart is what preserves ml_spec's standing evidence that
# the governed ML modules reach nothing but std.
add_executable(ml_tools_spec
    ml/MlToolsSpecMain.cpp
    ml/SafetensorsTests.cpp
    ml/WeightSwapTests.cpp
    ml/EmitTests.cpp
)

target_link_libraries(ml_tools_spec PRIVATE MduX::MlBakeLib speclab::speclab)
target_include_directories(ml_tools_spec PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

# WeightSwapTests reads the two committed model packages under generated/, a fixed location in the
# source tree rather than anything the build produces. It reads only, so CI's
# source-tree-cleanliness gate stays satisfied - the same arrangement shader_spec uses.
target_compile_definitions(ml_tools_spec PRIVATE MDUX_REPO_ROOT="${CMAKE_SOURCE_DIR}")

# Execute both halves of the generated-name rule over the same ids. A C++-only assertion cannot
# observe the CMake regex, which is the exact drift the shader emitter once shipped with.
set(mdux_model_identifier_parity_ids
    "ecg-demo" "a.b-c" "plain" "2d" "class" "already_fine" "a b" "model.v2")
set(mdux_model_identifier_parity_lines "")
foreach(mdux_model_identifier_parity_id IN LISTS mdux_model_identifier_parity_ids)
    mdux_model_identifier(mdux_model_identifier_parity_value
                          "${mdux_model_identifier_parity_id}")
    string(APPEND mdux_model_identifier_parity_lines
           "${mdux_model_identifier_parity_id}\t${mdux_model_identifier_parity_value}\n")
endforeach()
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/model_identifier_parity.tsv"
     "${mdux_model_identifier_parity_lines}")
target_compile_definitions(ml_tools_spec PRIVATE
    MDUX_MODEL_IDENTIFIER_PARITY_FILE="${CMAKE_CURRENT_BINARY_DIR}/model_identifier_parity.tsv")

set_target_properties(ml_tools_spec
    PROPERTIES
        CXX_STANDARD 23
        CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS OFF
)

if(TARGET __CMAKE::CXX23)
    set_target_properties(ml_tools_spec PROPERTIES CXX_MODULE_STD ON)
endif()

if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    target_compile_options(ml_tools_spec PRIVATE /experimental:module /std:c++latest)
endif()

mdux_discover_tests(ml_tools_spec)

# No-heap verification, layer 1 (issue #63): global operator new interposition.
#
# Its own binary because it replaces the global allocator - see tests/ml/NoHeapSpecMain.cpp.
add_executable(ml_noheap_spec
    ml/NoHeapSpecMain.cpp
    ml/NoHeapTests.cpp
)

target_link_libraries(ml_noheap_spec PRIVATE MduX::Core speclab::speclab)
target_include_directories(ml_noheap_spec PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

set_target_properties(ml_noheap_spec
    PROPERTIES
        CXX_STANDARD 23
        CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS OFF
)

if(TARGET __CMAKE::CXX23)
    set_target_properties(ml_noheap_spec PROPERTIES CXX_MODULE_STD ON)
endif()

if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    target_compile_options(ml_noheap_spec PRIVATE /experimental:module /std:c++latest)
endif()

mdux_discover_tests(ml_noheap_spec)

# Screen runtime no-heap suite (issue #199)
#
# Its own binary for the reason ml_noheap_spec has one: it replaces the global operator new family,
# and that is a whole-program property. Keeping it out of medui_spec means those scenarios run
# against the ordinary allocator, and a failure here names the no-heap property rather than
# appearing as one line among two dozen unrelated ones.
add_executable(medui_noheap_spec
    medui/ScreenNoHeapSpecMain.cpp
    medui/ScreenNoHeapTests.cpp
)

target_link_libraries(medui_noheap_spec PRIVATE MduX::Core speclab::speclab)
target_include_directories(medui_noheap_spec PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

set_target_properties(medui_noheap_spec
    PROPERTIES
        CXX_STANDARD 23
        CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS OFF
)

if(TARGET __CMAKE::CXX23)
    set_target_properties(medui_noheap_spec PROPERTIES CXX_MODULE_STD ON)
endif()

if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    target_compile_options(medui_noheap_spec PRIVATE /experimental:module /std:c++latest)
endif()

mdux_discover_tests(medui_noheap_spec)

# The same layer-1 measurement for `mdux.medui.input` (#316): its own binary for the reason
# medui_noheap_spec has one - `CountingAllocations.hpp` replaces the global operator new family, so
# exactly one translation unit per binary may include it. The event queue and the field editor
# work entirely in caller-owned spans; this proves it, including on the refused-edit paths.
add_executable(input_noheap_spec
    medui/InputNoHeapSpecMain.cpp
    medui/InputNoHeapTests.cpp
)

target_link_libraries(input_noheap_spec PRIVATE MduX::Core speclab::speclab)
target_include_directories(input_noheap_spec PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

set_target_properties(input_noheap_spec
    PROPERTIES
        CXX_STANDARD 23
        CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS OFF
)

if(TARGET __CMAKE::CXX23)
    set_target_properties(input_noheap_spec PROPERTIES CXX_MODULE_STD ON)
endif()

if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    target_compile_options(input_noheap_spec PRIVATE /experimental:module /std:c++latest)
endif()

mdux_discover_tests(input_noheap_spec)

# The same layer-1 measurement for `mdux.draw` (#397): its own binary for the reason the others
# have one - `CountingAllocations.hpp` replaces the global operator new family. Every primitive
# tessellates into fixed-size arrays on the stack; this proves it on the accepted and refused paths.
add_executable(draw_noheap_spec
    draw/NoHeapSpecMain.cpp
    draw/NoHeapTests.cpp
)

target_link_libraries(draw_noheap_spec PRIVATE MduX::Core speclab::speclab)
target_include_directories(draw_noheap_spec PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

set_target_properties(draw_noheap_spec
    PROPERTIES
        CXX_STANDARD 23
        CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS OFF
)

if(TARGET __CMAKE::CXX23)
    set_target_properties(draw_noheap_spec PROPERTIES CXX_MODULE_STD ON)
endif()

if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    target_compile_options(draw_noheap_spec PRIVATE /experimental:module /std:c++latest)
endif()

mdux_discover_tests(draw_noheap_spec)

# No-heap verification, layer 2 (issue #63): object-file symbol scan.
#
# Catches an allocator reference at build time, in the PR that introduced it, rather than whenever
# someone next executes the path that would have allocated. The object list is written by
# file(GENERATE) rather than passed as a -D argument, because a generator expression producing a
# ;-separated list would be split into separate arguments by add_test().
set(mdux_ml_object_list "${CMAKE_CURRENT_BINARY_DIR}/ml_objects_$<CONFIG>.txt")
file(GENERATE
    OUTPUT "${mdux_ml_object_list}"
    CONTENT "$<JOIN:$<FILTER:$<TARGET_OBJECTS:MduXCore>,INCLUDE,/ml/>,\n>"
)

# The same scan over the screen runtime's objects (issue #199). The profile is named `ml-noheap` for
# historical reasons and what it forbids is not ML-specific - the allocation family and the throwing
# operators - so it is reused rather than copied under a second name. Renaming it would touch the ML
# wiring in a PR about screens; worth doing, separately.
set(mdux_screen_object_list "${CMAKE_CURRENT_BINARY_DIR}/screen_objects_$<CONFIG>.txt")
file(GENERATE
    OUTPUT "${mdux_screen_object_list}"
    CONTENT "$<JOIN:$<FILTER:$<TARGET_OBJECTS:MduXCore>,INCLUDE,/medui/>,\n>"
)

# And over mdux.draw's objects (#397), whose primitives tessellate on the stack and must keep doing so.
set(mdux_draw_object_list "${CMAKE_CURRENT_BINARY_DIR}/draw_objects_$<CONFIG>.txt")
file(GENERATE
    OUTPUT "${mdux_draw_object_list}"
    CONTENT "$<JOIN:$<FILTER:$<TARGET_OBJECTS:MduXCore>,INCLUDE,/draw/>,\n>"
)

# The same mechanism over the whole governed target (issue #116), with the forbidden set narrowed
# to the throw expression alone. No filter: every MduXCore object, module interfaces included.
#
# The allocator symbols cannot come along. mdux.evidence.json and mdux.governance allocate by
# design - they build strings and vectors - so the ml-noheap forbidden set applied here would fail
# on correct code. What generalises is the no-throwing half, which is a property ADR-005 asserts of
# the whole governed zone rather than only of the ML modules.
set(mdux_governed_object_list "${CMAKE_CURRENT_BINARY_DIR}/governed_objects_$<CONFIG>.txt")
file(GENERATE
    OUTPUT "${mdux_governed_object_list}"
    CONTENT "$<JOIN:$<TARGET_OBJECTS:MduXCore>,\n>"
)

if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    find_program(MDUX_SYMBOL_TOOL NAMES dumpbin)
    set(mdux_symbol_tool_kind "dumpbin")
else()
    # CMAKE_NM is set by the toolchain; fall back to a plain nm on PATH.
    if(CMAKE_NM)
        set(MDUX_SYMBOL_TOOL "${CMAKE_NM}")
    else()
        find_program(MDUX_SYMBOL_TOOL NAMES nm)
    endif()
    set(mdux_symbol_tool_kind "nm")
endif()

# Whether the standard library leaves its own throw sites indistinguishable from a source `throw`
# in the object. That is a property of the *standard library*, not of the platform: libc++ routes
# its string/vector failure paths straight through `__cxa_throw`, which is the same symbol a
# hand-written throw emits, while libstdc++ uses out-of-line helpers that the scan can tell apart.
# Keying this on APPLE happened to be right for the one macOS leg and wrong in principle - a Linux
# Clang build with -stdlib=libc++ would gate on libc++'s own throws and fail for a reason that is
# not a defect. Ask the compiler instead. See cmake/MduXNoHeapScan.cmake's header.
include(CheckCXXSourceCompiles)
check_cxx_source_compiles("
#include <version>
#ifndef _LIBCPP_VERSION
#error not libc++
#endif
int main() { return 0; }
" MDUX_STDLIB_IS_LIBCXX)

if(MDUX_SYMBOL_TOOL)
    add_test(NAME screen.noheap.symbolScan
        COMMAND ${CMAKE_COMMAND}
            -DMDUX_SCAN_PROFILE=ml-noheap
            -DMDUX_NOHEAP_OBJECT_LIST=${mdux_screen_object_list}
            -DMDUX_NOHEAP_TOOL=${mdux_symbol_tool_kind}
            -DMDUX_NOHEAP_COMMAND=${MDUX_SYMBOL_TOOL}
            -P ${CMAKE_SOURCE_DIR}/cmake/MduXNoHeapScan.cmake
    )
    set_tests_properties(screen.noheap.symbolScan PROPERTIES LABELS "noheap")

    add_test(NAME draw.noheap.symbolScan
        COMMAND ${CMAKE_COMMAND}
            -DMDUX_SCAN_PROFILE=ml-noheap
            -DMDUX_NOHEAP_OBJECT_LIST=${mdux_draw_object_list}
            -DMDUX_NOHEAP_TOOL=${mdux_symbol_tool_kind}
            -DMDUX_NOHEAP_COMMAND=${MDUX_SYMBOL_TOOL}
            -P ${CMAKE_SOURCE_DIR}/cmake/MduXNoHeapScan.cmake
    )
    set_tests_properties(draw.noheap.symbolScan PROPERTIES LABELS "noheap")

    add_test(NAME ml.noheap.symbolScan
        COMMAND ${CMAKE_COMMAND}
            -DMDUX_SCAN_PROFILE=ml-noheap
            -DMDUX_NOHEAP_OBJECT_LIST=${mdux_ml_object_list}
            -DMDUX_NOHEAP_TOOL=${mdux_symbol_tool_kind}
            -DMDUX_NOHEAP_COMMAND=${MDUX_SYMBOL_TOOL}
            -P ${CMAKE_SOURCE_DIR}/cmake/MduXNoHeapScan.cmake
    )
    set_tests_properties(ml.noheap.symbolScan PROPERTIES LABELS "noheap")

    # Issue #116. Labelled `governed` rather than `noheap`: it is not a no-heap check, and a CI leg
    # selecting -L noheap should not silently start covering something else.
    add_test(NAME governed.noThrow.symbolScan
        COMMAND ${CMAKE_COMMAND}
            -DMDUX_SCAN_PROFILE=governed-throw
            -DMDUX_NOHEAP_OBJECT_LIST=${mdux_governed_object_list}
            -DMDUX_NOHEAP_TOOL=${mdux_symbol_tool_kind}
            -DMDUX_NOHEAP_COMMAND=${MDUX_SYMBOL_TOOL}
            -DMDUX_THROW_SYMBOLS_AMBIGUOUS=${MDUX_STDLIB_IS_LIBCXX}
            -P ${CMAKE_SOURCE_DIR}/cmake/MduXNoHeapScan.cmake
    )
    set_tests_properties(governed.noThrow.symbolScan PROPERTIES LABELS "governed")

    # The negative fixture. See tests/governed/ThrowFixture.cpp for why a scan that only ever runs
    # against conforming code is not yet evidence of anything.
    #
    # MSVC and macOS/libc++ are excluded because their standard-library throw sites use the same
    # object symbol as a hand-written throw (`_CxxThrowException` or `__cxa_throw`). The profile
    # therefore forbids nothing there, and a negative test needs something to be forbidden before
    # it can prove rejection works. mdux-governed-lint is the source-level gate on those legs.
    #
    # CXX_SCAN_FOR_MODULES OFF keeps this object out of the module dependency graph: it declares no
    # module and imports none, and a fixture whose job is to be non-conforming has no business in
    # anyone's dyndep.
    if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC" OR MDUX_STDLIB_IS_LIBCXX)
        message(STATUS
            "governed.noThrow.symbolScan.negative not registered on this standard library - the "
            "governed-throw profile cannot distinguish library and source throws, so there is nothing for a negative test to "
            "prove. mdux-governed-lint covers the rule on this toolchain.")
    else()
        add_library(mdux_throw_fixture OBJECT governed/ThrowFixture.cpp)
        set_target_properties(mdux_throw_fixture
            PROPERTIES
                CXX_STANDARD 23
                CXX_STANDARD_REQUIRED ON
                CXX_EXTENSIONS OFF
                CXX_SCAN_FOR_MODULES OFF
        )

        set(mdux_throw_fixture_object_list
            "${CMAKE_CURRENT_BINARY_DIR}/throw_fixture_objects_$<CONFIG>.txt")
        file(GENERATE
            OUTPUT "${mdux_throw_fixture_object_list}"
            CONTENT "$<JOIN:$<TARGET_OBJECTS:mdux_throw_fixture>,\n>"
        )

        add_test(NAME governed.noThrow.symbolScan.negative
            COMMAND ${CMAKE_COMMAND}
                -DMDUX_SCAN_PROFILE=governed-throw
                -DMDUX_NOHEAP_OBJECT_LIST=${mdux_throw_fixture_object_list}
                -DMDUX_NOHEAP_TOOL=${mdux_symbol_tool_kind}
                -DMDUX_NOHEAP_COMMAND=${MDUX_SYMBOL_TOOL}
                -P ${CMAKE_SOURCE_DIR}/cmake/MduXNoHeapScan.cmake
        )
        # PASS_REGULAR_EXPRESSION rather than WILL_FAIL, and the two must not be combined. When
        # PASS_REGULAR_EXPRESSION is set CTest ignores the exit status and passes the test iff the
        # regex matches, so it already accommodates the expected non-zero exit; adding WILL_FAIL
        # then *inverts* that verdict and turns the correct outcome into a reported failure
        # (observed).
        #
        # Matching the message rather than merely the exit status is what makes this a real
        # negative test. A bare WILL_FAIL would be satisfied by a missing object, a misspelled
        # profile or a bad path - every way of failing except the one being verified.
        set_tests_properties(governed.noThrow.symbolScan.negative
            PROPERTIES
                PASS_REGULAR_EXPRESSION "Symbol scan violation \\(profile 'governed-throw'\\)"
                LABELS "governed"
        )
    endif()
else()
    # Deliberately not silent. A missing tool means these layers are not running, and nothing else
    # covers what they cover.
    message(WARNING
        "No symbol tool (nm/dumpbin) found - ml.noheap.symbolScan and governed.noThrow.symbolScan "
        "will not run, so issue #63's layer 2 and issue #116's object-level no-throw check are "
        "both unverified in this build.")
endif()

# ---------------------------------------------------------------------------
# The windowed presentation + input adapter (#317, ADR-019)
# ---------------------------------------------------------------------------

# The pure half of the adapter — the GLFW -> mdux.medui.input translation table — unit-tested with
# no window and no display. Links `glfw` for the key constants only (no glfwInit).
#
# When examples pull GLFW via CPM the `glfw` target is global and already visible here; when they
# find it with find_package() the imported target is scoped to examples/, so re-resolve it.
if(NOT TARGET glfw)
    find_package(glfw3 QUIET)
endif()
if(TARGET glfw)
    add_executable(glfw_translation_spec
        adapter/GlfwTranslationMain.cpp
        adapter/GlfwTranslationTests.cpp
    )
    target_link_libraries(glfw_translation_spec PRIVATE MduX::Core speclab::speclab glfw)
    target_include_directories(glfw_translation_spec
        PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/examples/support)
    set_target_properties(glfw_translation_spec
        PROPERTIES
            CXX_STANDARD 23
            CXX_STANDARD_REQUIRED ON
            CXX_EXTENSIONS OFF
    )
    if(TARGET __CMAKE::CXX23)
        set_target_properties(glfw_translation_spec PROPERTIES CXX_MODULE_STD ON)
    endif()
    if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
        target_compile_options(glfw_translation_spec PRIVATE /experimental:module /std:c++latest)
    endif()
    mdux_discover_tests(glfw_translation_spec)
endif()

# The assembled monitor update (`examples/support/MonitorApp.hpp`, #318) - unit-tested with no
# window, no Vulkan and no display. `updateMonitor()` is `std` and `mdux.medui.*`, so this links
# MduX::Core and the committed endoscope-monitor screen module and nothing else. The `--headless-smoke`
# mode of the example is the end-to-end counterpart that also renders a frame.
add_executable(monitor_loop_spec
    adapter/MonitorLoopMain.cpp
    adapter/MonitorLoopTests.cpp
)
target_sources(monitor_loop_spec
    PRIVATE
        FILE_SET generated_screen_modules
            TYPE CXX_MODULES
            BASE_DIRS ${MDUX_GENERATED_SCREEN_DIR}
            FILES ${MDUX_ENDOSCOPE_SCREEN_MODULE}
)
add_dependencies(monitor_loop_spec emit-screen-endoscope-monitor)
target_link_libraries(monitor_loop_spec PRIVATE MduX::Core speclab::speclab)
target_include_directories(monitor_loop_spec
    PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${MDUX_GENERATED_SCREEN_DIR} ${CMAKE_SOURCE_DIR}/examples/support)
target_compile_definitions(monitor_loop_spec PRIVATE MDUX_REPO_ROOT="${CMAKE_SOURCE_DIR}")
set_target_properties(monitor_loop_spec
    PROPERTIES
        CXX_STANDARD 23
        CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS OFF
)
if(TARGET __CMAKE::CXX23)
    set_target_properties(monitor_loop_spec PROPERTIES CXX_MODULE_STD ON)
endif()
if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    target_compile_options(monitor_loop_spec PRIVATE /experimental:module /std:c++latest)
endif()
mdux_discover_tests(monitor_loop_spec)

# ---------------------------------------------------------------------------
# The interaction-scenario compiler and its committed artifact (#319, ADR-020)
# ---------------------------------------------------------------------------
#
# scenario_tools_spec - the host tool: the `.scenario` line parser (every SCN0NN rejection path),
#   the baker's run()/verify() over the committed scenario, and the emitter's round-trip. Links
#   MduX::ScenarioLib, so it is deliberately apart from scenario_spec, whose MduX::Core-only link
#   line is the standing evidence that a device reaching a compiled scenario links no compiler.
add_executable(scenario_tools_spec
    scenario/ScenarioToolsSpecMain.cpp
    scenario/ScenarioScriptTests.cpp
)
target_link_libraries(scenario_tools_spec PRIVATE MduX::ScenarioLib speclab::speclab)
target_include_directories(scenario_tools_spec PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(scenario_tools_spec PRIVATE MDUX_REPO_ROOT="${CMAKE_SOURCE_DIR}")
set_target_properties(scenario_tools_spec PROPERTIES CXX_STANDARD 23 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
if(TARGET __CMAKE::CXX23)
    set_target_properties(scenario_tools_spec PROPERTIES CXX_MODULE_STD ON)
endif()
if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    target_compile_options(scenario_tools_spec PRIVATE /experimental:module /std:c++latest)
endif()
mdux_discover_tests(scenario_tools_spec)

# scenario_spec - the governed side: the committed scenario as generated `constexpr` C++, and
#   CompiledScenario::validate()'s refusals. Links MduX::Core and the generated scenario module.
add_executable(scenario_spec
    scenario/ScenarioSpecMain.cpp
    scenario/GeneratedScenarioTests.cpp
    scenario/ReplayTests.cpp
)
target_sources(scenario_spec
    PRIVATE
        FILE_SET generated_scenario_modules
            TYPE CXX_MODULES
            BASE_DIRS ${MDUX_GENERATED_SCENARIO_DIR}
            FILES ${MDUX_ENDOSCOPE_SCENARIO_MODULE}
        FILE_SET generated_screen_modules
            TYPE CXX_MODULES
            BASE_DIRS ${MDUX_GENERATED_SCREEN_DIR}
            FILES ${MDUX_ENDOSCOPE_SCREEN_MODULE}
)
add_dependencies(scenario_spec emit-scenario-endoscope-monitor-basics emit-screen-endoscope-monitor)
target_link_libraries(scenario_spec PRIVATE MduX::Core speclab::speclab)
target_include_directories(scenario_spec PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${MDUX_GENERATED_SCENARIO_DIR} ${MDUX_GENERATED_SCREEN_DIR})
target_compile_definitions(scenario_spec PRIVATE MDUX_REPO_ROOT="${CMAKE_SOURCE_DIR}")
set_target_properties(scenario_spec PROPERTIES CXX_STANDARD 23 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
if(TARGET __CMAKE::CXX23)
    set_target_properties(scenario_spec PROPERTIES CXX_MODULE_STD ON)
endif()
if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    target_compile_options(scenario_spec PRIVATE /experimental:module /std:c++latest)
endif()
mdux_discover_tests(scenario_spec)

# scenario_noheap_spec - its own binary, medui_noheap_spec's reason: it replaces the global
#   operator new family, which one TU per binary may do.
add_executable(scenario_noheap_spec
    scenario/ScenarioSpecMain.cpp
    scenario/ScenarioNoHeapTests.cpp
)
target_link_libraries(scenario_noheap_spec PRIVATE MduX::Core speclab::speclab)
target_include_directories(scenario_noheap_spec PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
set_target_properties(scenario_noheap_spec PROPERTIES CXX_STANDARD 23 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
if(TARGET __CMAKE::CXX23)
    set_target_properties(scenario_noheap_spec PROPERTIES CXX_MODULE_STD ON)
endif()
if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    target_compile_options(scenario_noheap_spec PRIVATE /experimental:module /std:c++latest)
endif()
mdux_discover_tests(scenario_noheap_spec)

# `MedicalScreenMonitorExample` is built by examples/CMakeLists.txt, which is processed before
# enable_testing() - so its CI checks are registered here instead, where add_test() takes effect.
#
# example.monitor.smoke  - the bounded windowed presentation smoke path (ADR-019 clause 5): a real
#                          swapchain + vkQueuePresentKHR under the CI leg's display/ICD. No
#                          SKIP_RETURN_CODE, so an absent display or device is a failure, never a
#                          CTest Skip - a broken ICD cannot make this a silent no-op. **Not** labelled
#                          `pixel`: it needs a window server, so it runs in the unfiltered "Run
#                          Tests" step (Xvfb on Linux, the desktop session on Windows/macOS) and not
#                          in the headless `-L pixel` step, which has no display.
# example.monitor.headless{,.fr} - a fixed script of events driven through the same updateMonitor()
#                            the window uses (#318, ADR-018 clause 6), then one frame rendered
#                            through mdux.render.offscreen with no window: deterministic evidence
#                            that the refused edits, the resolved freeze/emergency-halt actions and
#                            the painted content all hold, in each approved locale. Headless, so it
#                            is `-L pixel` like the rest of the offscreen suite.
if(MDUX_BUILD_EXAMPLES AND TARGET MedicalScreenMonitorExample)
    add_test(NAME example.monitor.smoke
             COMMAND MedicalScreenMonitorExample --smoke-test)
    set_tests_properties(example.monitor.smoke PROPERTIES TIMEOUT 120)

    add_test(NAME example.monitor.headless
             COMMAND MedicalScreenMonitorExample --headless-smoke)
    set_tests_properties(example.monitor.headless PROPERTIES LABELS "pixel" TIMEOUT 120)

    add_test(NAME example.monitor.headless.fr
             COMMAND MedicalScreenMonitorExample --headless-smoke --locale=fr-FR)
    set_tests_properties(example.monitor.headless.fr PROPERTIES LABELS "pixel" TIMEOUT 120)

    # example.monitor.replay - the committed endoscope-monitor-basics scenario replayed through the
    # same updateMonitor() loop the window drives (#320, ADR-020 §3), rendering one offscreen frame
    # per `capture` marker. Fails on a failed expectation, a queue that overflows, a missing capture
    # or a render failure. Headless, `-L pixel` like the rest of the offscreen suite.
    add_test(NAME example.monitor.replay
             COMMAND MedicalScreenMonitorExample --replay=endoscope-monitor-basics)
    set_tests_properties(example.monitor.replay PROPERTIES LABELS "pixel" TIMEOUT 120)
endif()

if(MDUX_BUILD_PREVIEW)
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    set(previewModes contract pixel)
    # Elevated Windows loaders ignore ICD environment overrides and use the registered driver.
    if(NOT WIN32)
        list(APPEND previewModes no-device)
    endif()
    foreach(previewMode IN LISTS previewModes)
        add_test(NAME preview.${previewMode}
            COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/preview/PreviewTests.py
                $<TARGET_FILE:mdux-preview> ${PROJECT_SOURCE_DIR} ${previewMode})
        set_tests_properties(preview.${previewMode} PROPERTIES LABELS "preview" TIMEOUT 180)
    endforeach()
    set_tests_properties(preview.pixel PROPERTIES LABELS "preview;pixel")
    # Studio documents and change proposals against real git (#327, ADR-025). Compiles, never renders.
    add_test(NAME preview.proposals
        COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/preview/ProposalTests.py
            $<TARGET_FILE:mdux-preview> ${PROJECT_SOURCE_DIR})
    set_tests_properties(preview.proposals PROPERTIES LABELS "preview" TIMEOUT 300)
    # The browser workflow test drives the embedded Studio in headless Chrome or Chromium, and renders
    # through the production GPU path. CI legs that have a browser assert it with `ctest -L studio`.
    find_program(MDUX_STUDIO_BROWSER
        NAMES google-chrome google-chrome-stable chromium chromium-browser chrome "Google Chrome"
        PATHS "/Applications/Google Chrome.app/Contents/MacOS"
              "$ENV{PROGRAMFILES}/Google/Chrome/Application"
              "$ENV{LOCALAPPDATA}/Google/Chrome/Application"
        DOC "Chrome or Chromium for the preview.studio browser workflow test")
    if(MDUX_STUDIO_BROWSER)
        add_test(NAME preview.studio
            COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/preview/StudioBrowserTests.py
                $<TARGET_FILE:mdux-preview> ${PROJECT_SOURCE_DIR} ${MDUX_STUDIO_BROWSER})
        set_tests_properties(preview.studio PROPERTIES LABELS "preview;studio" TIMEOUT 300)
    else()
        message(STATUS "preview.studio not registered: no Chrome or Chromium found (set MDUX_STUDIO_BROWSER)")
    endif()
endif()

# The coverage checker's own self-test (#360): it reads hand-written compile commands, including
# ones whose later options switch the sanitizers off or recovery back on, so it needs no sanitizer
# build and runs in every build. Labelled `build` rather than `sanitizer-coverage`, so it cannot
# satisfy sanitizers.yml's --no-tests=error selection in place of the real check below.
add_test(NAME sanitizers.coverage.selftest
    COMMAND ${CMAKE_COMMAND}
        "-DCHECKER=${PROJECT_SOURCE_DIR}/cmake/CheckSanitizerCoverage.cmake"
        "-DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/sanitizer-coverage-selftest"
        -P ${PROJECT_SOURCE_DIR}/cmake/TestCheckSanitizerCoverage.cmake)
set_tests_properties(sanitizers.coverage.selftest PROPERTIES LABELS "build")

# Sanitizer coverage (#360). Registered only when enable_sanitizers() switched a sanitizer on, and
# asserted by name in sanitizers.yml with --no-tests=error, so a job that stopped registering it
# fails instead of passing. It reads compile_commands.json and fails if any translation unit lacks
# the sanitizer flags, or if a target named here compiled nothing. The targets are the ones the
# ASan+UBSan job used to leave uninstrumented: the governed library, the host libraries, and the
# MduXTest suites that link only MduX::Core. mdux_test_framework is named because, since #386, it is
# the one target that compiles MduXTest.cppm; compliance_tests replaced the removed unit_tests.
if(MDUX_SANITIZER_FLAGS)
    set(MDUX_SANITIZER_REQUIRED_TARGETS
        MduXCore MduX MduXToolsCommon MduXMeduiLib MduXShaderBakeLib MduXMlBakeLib MduXTextBakeLib
        MduXImageBakeLib mdux_test_framework core_tests evidence_tests tools_tests compliance_tests
        draw_spec)
    # Comma-joined: a semicolon list would be split into separate arguments on its way to CTest.
    string(JOIN "," MDUX_SANITIZER_REQUIRED_TARGETS ${MDUX_SANITIZER_REQUIRED_TARGETS})
    add_test(NAME sanitizers.coverage
        COMMAND ${CMAKE_COMMAND}
            "-DCOMPILE_COMMANDS=${PROJECT_BINARY_DIR}/compile_commands.json"
            "-DSANITIZER_FLAGS=${MDUX_SANITIZER_FLAGS}"
            "-DREQUIRED_TARGETS=${MDUX_SANITIZER_REQUIRED_TARGETS}"
            -P ${PROJECT_SOURCE_DIR}/cmake/CheckSanitizerCoverage.cmake)
    set_tests_properties(sanitizers.coverage PROPERTIES LABELS "sanitizer-coverage")
endif()
