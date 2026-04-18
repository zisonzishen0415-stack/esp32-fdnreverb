idf_component_register(SRCS "main.c"
                       INCLUDE_DIRS "."
                       REQUIRES audio_driver fdn_reverb presets input_handler)