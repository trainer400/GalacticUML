# Capture the compressor's C array without relying on shell redirection
execute_process(
    COMMAND "${COMPRESSOR}" "${FONT}" "${SYMBOL}"
    OUTPUT_VARIABLE data
    RESULT_VARIABLE result
)
if(NOT result STREQUAL "0")
    message(FATAL_ERROR "Could not compress ${FONT} (${result})")
endif()
file(WRITE "${OUTPUT}" "${data}")
