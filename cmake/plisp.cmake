################################
# p'lisp (Clojure for tiny places)
# The language is a Rust static library, vendor/plisp-tic, built here with
# cargo. Pass -DPLISP_TIC_LIB=<path to a prebuilt libplisp_tic.a> to skip that.
################################

option(BUILD_WITH_PLISP "p'lisp Enabled" ${BUILD_WITH_ALL})
message("BUILD_WITH_PLISP: ${BUILD_WITH_PLISP}")

if(BUILD_WITH_PLISP)

    if(NOT PLISP_TIC_LIB)
        find_program(CARGO cargo HINTS $ENV{HOME}/.cargo/bin REQUIRED)

        set(PLISP_TIC_DIR ${THIRDPARTY_DIR}/plisp-tic)
        set(PLISP_TIC_TARGET_DIR ${CMAKE_BINARY_DIR}/plisp-tic)

        if(EMSCRIPTEN)
            set(PLISP_RUST_TARGET wasm32-unknown-emscripten)
        elseif(DEFINED ENV{PLISP_RUST_TARGET})
            set(PLISP_RUST_TARGET $ENV{PLISP_RUST_TARGET})
        endif()

        if(PLISP_RUST_TARGET)
            set(PLISP_CARGO_TARGET --target ${PLISP_RUST_TARGET})
            set(PLISP_TIC_OUT ${PLISP_TIC_TARGET_DIR}/${PLISP_RUST_TARGET}/release)
        else()
            set(PLISP_CARGO_TARGET)
            set(PLISP_TIC_OUT ${PLISP_TIC_TARGET_DIR}/release)
        endif()

        if(MSVC)
            set(PLISP_TIC_LIB ${PLISP_TIC_OUT}/plisp_tic.lib)
        else()
            set(PLISP_TIC_LIB ${PLISP_TIC_OUT}/libplisp_tic.a)
        endif()

        add_custom_command(
            OUTPUT ${PLISP_TIC_LIB}
            COMMAND ${CARGO} build --release --locked ${PLISP_CARGO_TARGET}
                    --manifest-path ${PLISP_TIC_DIR}/Cargo.toml
                    --target-dir ${PLISP_TIC_TARGET_DIR}
            DEPENDS ${PLISP_TIC_DIR}/Cargo.toml ${PLISP_TIC_DIR}/Cargo.lock ${PLISP_TIC_DIR}/src/lib.rs
            COMMENT "Building the p'lisp runtime with cargo"
            VERBATIM)

        add_custom_target(plisp_tic_rust DEPENDS ${PLISP_TIC_LIB})
    endif()

    add_library(plisp ${TIC_RUNTIME} ${CMAKE_SOURCE_DIR}/src/api/plisp.c)

    if(TARGET plisp_tic_rust)
        add_dependencies(plisp plisp_tic_rust)
    endif()

    if(NOT BUILD_STATIC)
        set_target_properties(plisp PROPERTIES PREFIX "")
    else()
        target_compile_definitions(plisp INTERFACE TIC_BUILD_WITH_PLISP=1)
    endif()

    target_link_libraries(plisp PRIVATE runtime ${PLISP_TIC_LIB})

    if(WIN32)
        target_link_libraries(plisp PRIVATE ws2_32 userenv bcrypt ntdll)
    elseif(NOT EMSCRIPTEN)
        target_link_libraries(plisp PRIVATE m ${CMAKE_DL_LIBS} pthread)
    endif()

    target_include_directories(plisp
        PRIVATE
            ${CMAKE_SOURCE_DIR}/include
            ${CMAKE_SOURCE_DIR}/src
    )
endif()
