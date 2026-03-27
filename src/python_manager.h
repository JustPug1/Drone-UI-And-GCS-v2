#pragma once

#define PY_SSIZE_T_CLEAN
#include <Python.h>
#include <iostream>
#include <memory>
#include <string>

struct PyObjectDeleter {
    void operator()(PyObject* obj) const {
        Py_XDECREF(obj);
    }
};

using SmartPyPtr = std::unique_ptr<PyObject, PyObjectDeleter>;  

/**
 * @brief Updated to hold CRSF telemetry (Voltage and Mode).
 * You can keep roll, pitch, and yaw here if your 3D renderer still needs 
 * them, but they will be fed directly from your Xbox controller logic.
 */

struct DroneTelemetry {
    double voltage = 0.0;
    std::string flight_mode = "UNKNOWN";
    double pitch = 0.0;
    double roll = 0.0;
    double yaw = 0.0;
    double altitude = 0.0;
};

class PythonManager { 
public:
    PythonManager(const std::string& moduleName);
    ~PythonManager();

    std::string callStringFunc(const std::string& funcName);
    void sendCommand(const std::string& funcName, const std::string& arg);

    // Pulls the voltage and flight mode from the CRSF background thread
    DroneTelemetry getTelemetry();

    // Sends control data to the Python class instance
    void sendControlData(double roll, double pitch, double yaw, double throttle, bool isArmed);

private:
    SmartPyPtr m_pModule;
    
    // NEW: Holds the actual instance of the CRSF_Radio class
    SmartPyPtr m_pRadioInstance; 
};
