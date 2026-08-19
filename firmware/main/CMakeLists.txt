idf_component_register(
    SRCS
        "app_main.c"
        "state_machine.c"
        "dose_tracker.c"
        "flash_store.c"
        "safety_protocol.c"
        "motor.c"
        "sensors.c"
        "power.c"
        "ble_service.c"
        "alarm.c"
    INCLUDE_DIRS "."
)
