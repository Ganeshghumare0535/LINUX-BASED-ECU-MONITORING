#ifndef SHARED_TYPES_H
#define SHARED_TYPES_H

// Battery Data Structure
typedef struct {
    int timestamp;
    double SOC;
    double SOH;
    double terminal_voltage;
    double battery_current;
} BMS_Var;

// Motor Data Structure
typedef struct {
    int timestamp;
    double speed;
    double torque;
    double voltage;
    double current;
} MotorParameter;

// Fault message structure sent through the pipe from child to parent
typedef struct {
    char source[16];
    char issue[64];
} FaultAlert;

#endif


