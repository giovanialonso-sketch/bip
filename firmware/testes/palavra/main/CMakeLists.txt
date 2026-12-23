idf_component_register(SRCS "main.cc")
# Os comandos vêm do mesmo arquivo que a placa usa.
target_add_binary_data(${COMPONENT_LIB} "../../../placa/palavras.json" TEXT)
esptool_py_flash_to_partition(flash "audio" "${CMAKE_CURRENT_LIST_DIR}/../audio.bin")
