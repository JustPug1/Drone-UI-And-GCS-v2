#include "python_manager.h"

PythonManager::PythonManager(const std::string& moduleName) {
    std::cout << "[Manager] Initializing Python Interpreter..." << std::endl;
    Py_Initialize();

    PyRun_SimpleString("import sys; sys.path.extend(['./python_scripts', '../python_scripts'])");

    SmartPyPtr pName(PyUnicode_DecodeFSDefault(moduleName.c_str()));
    m_pModule.reset(PyImport_Import(pName.get()));

    if (!m_pModule) {
        PyErr_Print();
        throw std::runtime_error("Failed to load Python module: " + moduleName);
    }

    // --- NEW: Instantiate the CRSF_Radio class ---
    SmartPyPtr pClass(PyObject_GetAttrString(m_pModule.get(), "CRSF_Radio"));
    if (pClass && PyCallable_Check(pClass.get())) {
        // Calling the class object creates an instance
        m_pRadioInstance.reset(PyObject_CallObject(pClass.get(), nullptr));
    }

    if (!m_pRadioInstance) {
        PyErr_Print();
        throw std::runtime_error("Failed to instantiate CRSF_Radio class. Check COM port in python script!");
    }
    std::cout << "[Manager] CRSF_Radio instance created successfully." << std::endl;
}

PythonManager::~PythonManager() {
    std::cout << "[Manager] Shutting down Python Interpreter..." << std::endl;
    
    // --- NEW: Safely shut down the Python background thread ---
    if (m_pRadioInstance) {
        SmartPyPtr pCloseResult(PyObject_CallMethod(m_pRadioInstance.get(), "close", nullptr));
        m_pRadioInstance.reset(); 
    }

    m_pModule.reset(); 
    Py_FinalizeEx();
}

std::string PythonManager::callStringFunc(const std::string& funcName) {
    // Left intact for backwards compatibility with other scripts
    SmartPyPtr pFunc(PyObject_GetAttrString(m_pModule.get(), funcName.c_str()));
    if (pFunc && PyCallable_Check(pFunc.get())) {
        SmartPyPtr pValue(PyObject_CallObject(pFunc.get(), nullptr));
        if (pValue) return PyUnicode_AsUTF8(pValue.get());
    }
    PyErr_Print();
    return "ERROR";
}

void PythonManager::sendCommand(const std::string& funcName, const std::string& arg) {
    // Left intact for backwards compatibility
    SmartPyPtr pFunc(PyObject_GetAttrString(m_pModule.get(), funcName.c_str()));
    if (pFunc && PyCallable_Check(pFunc.get())) {
        SmartPyPtr pArgs(PyTuple_New(1));
        PyTuple_SetItem(pArgs.get(), 0, PyUnicode_FromString(arg.c_str())); 
        SmartPyPtr pResult(PyObject_CallObject(pFunc.get(), pArgs.get()));
    }
}

DroneTelemetry PythonManager::getTelemetry() {
    DroneTelemetry data; 

    if (!m_pRadioInstance.get()) return data;

    // Call 'get_telemetry' on our Python CRSF_Radio instance
    SmartPyPtr pDict(PyObject_CallMethod(m_pRadioInstance.get(), "get_telemetry", nullptr));

    if (pDict && PyDict_Check(pDict.get())) {
        // --- Helper to extract Floats ---
        auto getFloat = [&](const char* key) -> double {
            PyObject* pObj = PyDict_GetItemString(pDict.get(), key);
            return (pObj && PyFloat_Check(pObj)) ? PyFloat_AsDouble(pObj) : 0.0;
        };

        // --- Extract Values ---
        data.voltage  = getFloat("voltage");
        data.pitch    = getFloat("pitch");
        data.roll     = getFloat("roll");
        data.yaw      = getFloat("yaw");
        data.altitude = getFloat("altitude");

        // --- Extract Flight Mode String ---
        PyObject* pMode = PyDict_GetItemString(pDict.get(), "mode");
        if (pMode && PyUnicode_Check(pMode)) {
            const char* modeStr = PyUnicode_AsUTF8(pMode);
            if (modeStr) data.flight_mode = modeStr;
        }

        if (PyErr_Occurred()) PyErr_Clear();
    } else if (PyErr_Occurred()) {
        PyErr_Print();
    }

    return data;
}

void PythonManager::sendControlData(double roll, double pitch, double yaw, double throttle, bool isArmed) {
    if (!m_pRadioInstance) return;

    // 1. Convert the boolean arm state into the CRSF PWM value (1500 = Armed, 1000 = Disarmed)
    int aux1_arm = isArmed ? 1500 : 1000;

    // 2. Call 'update_rc' on the instance.
    // WARNING: Notice the order! Python expects (roll, pitch, throttle, yaw, aux1)
    // The format string "ddddi" means 4 doubles, 1 integer.
    SmartPyPtr pResult(PyObject_CallMethod(
        m_pRadioInstance.get(), 
        "update_rc", 
        "ddddi", 
        roll, pitch, throttle, yaw, aux1_arm // Throttle is 3rd, Yaw is 4th
    ));

    if (!pResult) {
        std::cout << "[Manager] Error sending control data to Python!" << std::endl;
        PyErr_Print();
    }
}
