# Teste ponta a ponta (cmake -P): o executavel C++ gera um CSV e o parser do
# visualizador web (via Node) precisa aceita-lo com o numero certo de particulas.
# Variaveis: PFS_EXE, NODE, CHECK_SCRIPT, OUT_CSV
foreach(var PFS_EXE NODE CHECK_SCRIPT OUT_CSV)
    if(NOT DEFINED ${var})
        message(FATAL_ERROR "e2e_csv.cmake: variavel ${var} nao definida")
    endif()
endforeach()

set(particles 64)
file(REMOVE "${OUT_CSV}")

execute_process(
    COMMAND "${PFS_EXE}" --particles ${particles} --steps 350 --trail 60 --seed 3 --out "${OUT_CSV}"
    RESULT_VARIABLE sim_rc
    OUTPUT_VARIABLE sim_out
    ERROR_VARIABLE sim_err)
if(NOT sim_rc EQUAL 0)
    message(FATAL_ERROR "simulador falhou (${sim_rc}):\n${sim_out}\n${sim_err}")
endif()
if(NOT EXISTS "${OUT_CSV}")
    message(FATAL_ERROR "simulador nao gerou ${OUT_CSV}")
endif()

execute_process(
    COMMAND "${NODE}" "${CHECK_SCRIPT}" "${OUT_CSV}" ${particles}
    RESULT_VARIABLE node_rc
    OUTPUT_VARIABLE node_out
    ERROR_VARIABLE node_err)
message("${node_out}")
if(NOT node_rc EQUAL 0)
    message(FATAL_ERROR "parser web recusou o CSV do C++:\n${node_err}")
endif()
