add_executable(openmapper-core
    main.cpp
)

target_link_libraries(openmapper-core
    PRIVATE
        openmapper_core
        ole32
        shell32
)

if(MSVC)
    target_compile_options(openmapper-core PRIVATE /W4 /permissive- /utf-8)
    target_compile_definitions(openmapper-core PRIVATE NOMINMAX _CRT_SECURE_NO_WARNINGS)
endif()
