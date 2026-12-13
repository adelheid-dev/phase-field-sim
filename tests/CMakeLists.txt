function(pfs_add_test name)
    add_executable(${name} ${name}.cpp)
    target_link_libraries(${name} PRIVATE pfs pfs_warnings pfs_runtime)
    add_test(NAME ${name} COMMAND ${name})
    set_tests_properties(${name} PROPERTIES LABELS "unit")
endfunction()

pfs_add_test(test_vec3)
pfs_add_test(test_trail_buffer)
pfs_add_test(test_integrator)
pfs_add_test(test_phase_field)
pfs_add_test(test_simulation_engine)

# ---------------------------------------------------------------------------
# Linha de comando: entradas invalidas devem falhar com mensagem clara.
# PASS_REGULAR_EXPRESSION (e nao WILL_FAIL) para que um crash nao conte como sucesso.
# ---------------------------------------------------------------------------
function(pfs_cli_rejects name expected_regex)
    add_test(NAME cli_rejects_${name}
             COMMAND phase_field_sim ${ARGN} --steps 1 --out "${CMAKE_CURRENT_BINARY_DIR}/cli_${name}.csv")
    set_tests_properties(cli_rejects_${name} PROPERTIES
        PASS_REGULAR_EXPRESSION "${expected_regex}"
        LABELS "cli")
endfunction()

pfs_cli_rejects(dt_inf          "Valor real invalido para --dt"           --dt inf)
pfs_cli_rejects(dt_nan          "Valor real invalido para --dt"           --dt nan)
pfs_cli_rejects(dt_negative     "dt deve ser"                             --dt -0.01)
pfs_cli_rejects(particles_sign  "Valor inteiro invalido para --particles" --particles " -1")
pfs_cli_rejects(particles_zero  "numParticles deve ser > 0"               --particles 0)
pfs_cli_rejects(trail_one       "trailLength deve ser >= 2"               --trail 1)
pfs_cli_rejects(integrator      "Integrador desconhecido"                 --integrator leapfrog)
pfs_cli_rejects(unknown_option  "Opcao desconhecida"                      --bogus 1)

add_test(NAME cli_help COMMAND phase_field_sim --help)
set_tests_properties(cli_help PROPERTIES PASS_REGULAR_EXPRESSION "Uso:" LABELS "cli")

# ---------------------------------------------------------------------------
# Visualizador web (opcional: exige Node.js >= 18 para node:test).
# Sem Node os testes C++ continuam funcionando; o CMake apenas avisa.
# ---------------------------------------------------------------------------
option(PFS_WEB_TESTS "Registra os testes do parser web (requer Node.js >= 18)" ON)
if(PFS_WEB_TESTS)
    find_program(PFS_NODE_EXECUTABLE NAMES node nodejs)
    set(node_ok FALSE)
    if(PFS_NODE_EXECUTABLE)
        execute_process(COMMAND "${PFS_NODE_EXECUTABLE}" --version
                        OUTPUT_VARIABLE node_version OUTPUT_STRIP_TRAILING_WHITESPACE
                        RESULT_VARIABLE node_rc)
        string(REGEX MATCH "^v([0-9]+)" _ "${node_version}")
        if(node_rc EQUAL 0 AND CMAKE_MATCH_1 GREATER_EQUAL 18)
            set(node_ok TRUE)
        endif()
    endif()

    if(node_ok)
        message(STATUS "Testes web: Node ${node_version} (${PFS_NODE_EXECUTABLE})")
        set(web_dir "${CMAKE_CURRENT_SOURCE_DIR}/web")
        add_test(NAME web_trails_csv_parser
                 COMMAND "${PFS_NODE_EXECUTABLE}" --test "${web_dir}/trails_csv.test.mjs")
        add_test(NAME e2e_cpp_csv_to_web_parser
                 COMMAND "${CMAKE_COMMAND}"
                         -DPFS_EXE=$<TARGET_FILE:phase_field_sim>
                         -DNODE=${PFS_NODE_EXECUTABLE}
                         -DCHECK_SCRIPT=${web_dir}/check_trails_csv.mjs
                         -DOUT_CSV=${CMAKE_CURRENT_BINARY_DIR}/e2e_trails.csv
                         -P "${web_dir}/e2e_csv.cmake")
        set_tests_properties(web_trails_csv_parser e2e_cpp_csv_to_web_parser PROPERTIES LABELS "web")
    else()
        message(STATUS "Testes web desativados: Node.js >= 18 nao encontrado "
                       "(MSYS2: pacman -S mingw-w64-ucrt-x86_64-nodejs)")
    endif()
endif()
