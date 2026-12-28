/*
 * SPDX-FileCopyrightText: 2026-2026 Istituto Italiano di Tecnologia (IIT)
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef PORTMONITORPYTHON_H
#define PORTMONITORPYTHON_H

#include <string>
#include "PortMonitorBinding.h"

// Avoid linking against python3XX_d.lib in Debug builds on MSVC.
// Otherwise you need to python debug libs installed, which is not the case for most users.
#if defined(_MSC_VER) && defined(_DEBUG)
    #  include <cstddef>
    #  include <cstdio>
    #  include <cstdlib>
    #  undef _DEBUG
    #  include "Python.h"
    #  define _DEBUG
#else
    #  include "Python.h"
#endif


#include <mutex>

class PortMonitorPython : public PortMonitorBinding
{

public:
    PortMonitorPython();
    ~PortMonitorPython() override;

    bool load(const yarp::os::Property& options) override;
    bool setParams(const yarp::os::Property& params) override;
    bool getParams(yarp::os::Property& params) override;

    bool acceptData(yarp::os::Things& thing) override;
    yarp::os::Things& updateData(yarp::os::Things& thing) override;
    yarp::os::Things& updateReply(yarp::os::Things& thing) override;

    bool peerTrigged() override;
    bool canAccept() override;

    bool setAcceptConstraint(const char* constraint) override
    {
        if(!constraint) {
            return false;
        }
        PortMonitorPython::constraint = constraint;
        trimString(PortMonitorPython::constraint);
        return true;
    }

    const char* getAcceptConstraint() override {
        return constraint.c_str();
    }

    bool hasAccept() override {
        return bHasAcceptCallback;
    }

    bool hasUpdate() override {
        return bHasUpdateCallback;
    }

    bool hasUpdateReply() override {
        return bHasUpdateReplyCallback;
    }

private:
    std::string constraint;
    bool bHasAcceptCallback;
    bool bHasUpdateCallback;
    bool bHasUpdateReplyCallback;

    std::string m_path;
    std::string m_pythonScriptName = "monitor"; // Python module containing the functions/classes
    std::recursive_mutex m_monitor_mutex;

    bool classWrapper(PyObject* &pClassInstance, std::string methodName, PyObject* &pClassMethodArgs, PyObject* &pValue);
    bool functionWrapper(std::string functionName, PyObject* &pArgs, PyObject* &pValue);
    bool hasPythonFunction(const std::string& functionName);
    bool ensureYarpModuleLoaded();

    PyObject* m_classInstance{nullptr}; // Python object of the created class
    PyObject* m_lastUpdateResult{nullptr};
    PyObject* m_pModule{nullptr};

public:
    MonitorTrigger<PortMonitorPython>* trigger=nullptr;

private:
    void trimString(std::string& str);
    void searchReplace(std::string& str,
                       const std::string& oldStr, const std::string& newStr);
    bool isKeyword(const char* str);
    bool loadPythonModule(const std::string& moduleName, PyObject* &pModule);
};


#endif //PORTMONITORPYTHON_H
