idf_component_register(SRCS "main.cc")
# Os comandos vêm do mesmo arquivo que a placa usa.
target_add_binary_data(${COMPONENT_LIB} "../../../placa/palavras.json" TEXT)
