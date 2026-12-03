// @mode-description: Continuously reads Arduino analog input A0.

volatile int analog_a0_value = 0;

void setup() {
    pinMode(A0, INPUT);
    // `trt board read <address> A0` (ANALOG_READ 0x000C) answers with analog_a0_value.
    trt_runtime_publish_analog(0, &analog_a0_value);
}

void loop() {
    analog_a0_value = analogRead(A0);
}
