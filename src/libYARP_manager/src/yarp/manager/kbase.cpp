/*
 * SPDX-FileCopyrightText: 2006-2021 Istituto Italiano di Tecnologia (IIT)
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include <yarp/manager/kbase.h>
#include <yarp/manager/utility.h>
#include <yarp/manager/resource.h>
#include <yarp/manager/impl/paramresolver.h>

#include <cstdio>
#include <cctype>
#include <string>
#include <cstring>
#include <set>
#include <utility>
#include <vector>


using namespace yarp::manager;

namespace {

/**
 * Calls func on each text of the application that can contain application
 * parameters ($PAR{...}) and stores the text back when func changes it.
 * Stops at the first text for which func returns false, or when the changed
 * texts are not consistent (error is then set).
 */
template <typename Func>
bool forEachParamText(Application* application, Func func, std::string& error)
{
    auto visit = [&func](const char* value, auto&& store) {
        std::string text = value ? value : "";
        const std::string original = text;
        if (!func(text)) {
            return false;
        }
        if (text != original) {
            store(text.c_str());
        }
        return true;
    };

    auto visitResource = [&visit](ResYarpPort& res) {
        return visit(res.getName(), [&res](const char* s) { res.setName(s); })
            && visit(res.getPort(), [&res](const char* s) { res.setPort(s); })
            && visit(res.getRequest(), [&res](const char* s) { res.setRequest(s); })
            && visit(res.getReply(), [&res](const char* s) { res.setReply(s); });
    };

    for (int i = 0; i < application->resourcesCount(); i++) {
        if (!visitResource(application->getResourceAt(i))) {
            return false;
        }
    }

    for (int i = 0; i < application->imoduleCount(); i++) {
        ModuleInterface& mod = application->getImoduleAt(i);
        bool ok = visit(mod.getName(), [&mod](const char* s) { mod.setName(s); })
               && visit(mod.getHost(), [&mod](const char* s) { mod.setHost(s); })
               && visit(mod.getParam(), [&mod](const char* s) { mod.setParam(s); })
               && visit(mod.getWorkDir(), [&mod](const char* s) { mod.setWorkDir(s); })
               && visit(mod.getStdio(), [&mod](const char* s) { mod.setStdio(s); })
               && visit(mod.getBroker(), [&mod](const char* s) { mod.setBroker(s); })
               && visit(mod.getPrefix(), [&mod](const char* s) { mod.setPrefix(s); })
               && visit(mod.getEnvironment(), [&mod](const char* s) { mod.setEnvironment(s); })
               && visit(mod.getDisplay(), [&mod](const char* s) { mod.setDisplay(s); });
        if (ok && !strlen(mod.getName())) {
            error = "module name cannot be empty";
            return false;
        }
        for (int j = 0; ok && j < mod.portmapCount(); j++) {
            Portmap& portmap = mod.getPortmapAt(j);
            ok = visit(portmap.oldPort(), [&portmap](const char* s) { portmap = Portmap(s, portmap.newPort()); })
              && visit(portmap.newPort(), [&portmap](const char* s) { portmap = Portmap(portmap.oldPort(), s); });
        }
        for (auto itr = mod.getResources().begin(); ok && itr != mod.getResources().end(); itr++) {
            ok = visitResource(*itr);
        }
        if (!ok) {
            return false;
        }
    }

    for (int i = 0; i < application->connectionCount(); i++) {
        Connection& cnn = application->getConnectionAt(i);
        bool ok = visit(cnn.from(), [&cnn](const char* s) { cnn.setFrom(s); })
               && visit(cnn.to(), [&cnn](const char* s) { cnn.setTo(s); })
               && visit(cnn.carrier(), [&cnn](const char* s) { cnn.setCarrier(s); })
               && visit(cnn.qosFrom(), [&cnn](const char* s) { cnn.setQosFrom(s); })
               && visit(cnn.qosTo(), [&cnn](const char* s) { cnn.setQosTo(s); })
               && visit(cnn.getId(), [&cnn](const char* s) { cnn.setId(s); });
        if (!ok) {
            return false;
        }
    }

    for (int i = 0; i < application->arbitratorCount(); i++) {
        Arbitrator& arb = application->getArbitratorAt(i);
        if (!visit(arb.getPort(), [&arb](const char* s) { arb.setPort(s); })) {
            return false;
        }
        // the connection a rule refers to is the key of the rule map, so the
        // rules are added again when it changes
        std::vector<std::pair<std::string, std::string>> rules;
        bool changed = false;
        for (const auto& rule : arb.getRuleMap()) {
            std::string con = rule.first;
            std::string expr = rule.second;
            if (!visit(con.c_str(), [&con](const char* s) { con = s; })
                || !visit(expr.c_str(), [&expr](const char* s) { expr = s; })) {
                return false;
            }
            changed = changed || con != rule.first || expr != rule.second;
            rules.emplace_back(con, expr);
        }
        if (changed) {
            std::set<std::string> cons;
            for (const auto& rule : rules) {
                if (!cons.insert(rule.first).second) {
                    error = "arbitrator " + std::string(arb.getPort()) + " has two rules for connection '" + rule.first + "'";
                    return false;
                }
            }
            std::vector<std::string> oldCons;
            for (const auto& rule : arb.getRuleMap()) {
                oldCons.push_back(rule.first);
            }
            for (const auto& con : oldCons) {
                arb.removeRule(con.c_str());
            }
            for (const auto& rule : rules) {
                arb.addRule(rule.first.c_str(), rule.second.c_str());
            }
        }
    }

    for (int i = 0; i < application->iapplicationCount(); i++) {
        ApplicationInterface& iapp = application->getIapplicationAt(i);
        if (!visit(iapp.getPrefix(), [&iapp](const char* s) { iapp.setPrefix(s); })) {
            return false;
        }
        // values given to the parameters of the imported application can use
        // the parameters of this application
        for (auto& param : iapp.getAppParameters()) {
            if (!visit(param.second.c_str(), [&param](const char* s) { param.second = s; })) {
                return false;
            }
        }
    }

    return true;
}

} // namespace


bool KnowledgeBase::createFrom(ModuleLoader* _mloader,
                               AppLoader* _apploader, ResourceLoader* _resloader)
{
    modloader = _mloader;
    apploader = _apploader;
    resloader = _resloader;

    /**
     * Clearing graph
     */
    kbGraph.clear();
    tmpGraph.clear();
    selconnections.clear();
    selmodules.clear();
    selapplications.clear();
    selresources.clear();

    /*
     * Loading resources
     */
    if(resloader)
    {
        GenericResource* resource;
        resloader->reset();
        while ((resource = resloader->getNextResource())) {
            addResource(resource);
        }
    }

    /**
     * Loading modules
     */
    if(modloader)
    {
        Module* themodule;
        modloader->reset();
        while ((themodule = modloader->getNextModule())) {
            addModule(themodule);
        }
    }

    /**
     * Loading applications
     */
    if(apploader)
    {
        Application* application;
        apploader->reset();
        while ((application = apploader->getNextApplication())) {
            addApplication(application);
        }
    }

    return true;
}


bool KnowledgeBase::addApplication(Application* app, char** szAppName_, bool modifyName)
{
    __CHECK_NULLPTR(app);
    ErrorLogger* logger  = ErrorLogger::Instance();
    static std::map<std::string, int> mapId;
    app->setLabel(app->getName());
    if(kbGraph.hasNode(app))
    {
        if (mapId.find(std::string(app->getName())) == mapId.end()) {
            mapId[app->getName()] = 1;
        } else {
            mapId[app->getName()] = mapId[app->getName()] + 1;
        }
        OSTRINGSTREAM newlable;
        newlable<<app->getLabel()<<"("<<mapId[app->getName()]<<")";
        OSTRINGSTREAM msg;
        msg<<app->getName()<<" from "<<app->getXmlFile()<<" already exists.";
        logger->addWarning(msg);
        app->setName(newlable.str().c_str());
        app->setLabel(newlable.str().c_str());
    }

    if(modifyName){
        if (*szAppName_)
        {
            delete [] *szAppName_;
            *szAppName_ = nullptr;
        }
        size_t len = app->getNameLenght();
        *szAppName_ = new char[len + 1];
        strncpy(*szAppName_, app->getName(), len);
        (*szAppName_)[len] = '\0';
    }
    if(!kbGraph.addNode(app))
    {
        OSTRINGSTREAM msg;
        msg<<"Application "<<app->getName()<<" cannot be added to the graph.";
        logger->addError(msg);
        return false;
    }
    return true;
}


bool KnowledgeBase::addModule(Module* mod)
{
    __CHECK_NULLPTR(mod);

    ErrorLogger* logger  = ErrorLogger::Instance();
    mod->setLabel(mod->getName());
    if(kbGraph.hasNode(mod))
    {
        OSTRINGSTREAM msg;
        msg<<"Module "<<mod->getName()<<" already exists.";
        logger->addWarning(msg);
        return false;
    }
    if(!addModuleToGraph(kbGraph, mod))
    {
        OSTRINGSTREAM msg;
        msg<<"Module "<<mod->getName()<<" cannot be added to the graph.";
        logger->addError(msg);
        return false;
    }
    return true;
}


bool KnowledgeBase::addResource(GenericResource* res)
{
    __CHECK_NULLPTR(res);

    // a disabled resource should not be used.
    //if(res->getDisable())
    //    return true;

    ErrorLogger* logger  = ErrorLogger::Instance();
    res->setLabel(res->getName());
    if(kbGraph.hasNode(res))
    {
        OSTRINGSTREAM msg;
        msg<<"Resource "<<res->getName()<<" already exists.";
        logger->addWarning(msg);
        return false;
    }
    if(!kbGraph.addNode(res))
    {
        OSTRINGSTREAM msg;
        msg<<"Resource "<<res->getName()<<" cannot be added to the graph.";
        logger->addError(msg);
        return false;
    }
    return true;
}


bool KnowledgeBase::removeApplication(Application* app)
{
    return kbGraph.removeNode(app);
}

bool KnowledgeBase::removeModule(Module* mod)
{
    return removeModuleFromGraph(kbGraph, mod);
}

bool KnowledgeBase::removeResource(GenericResource* res)
{
    return kbGraph.removeNode(res);
}


const ApplicaitonPContainer& KnowledgeBase::getApplications(Application* parent)
{
    dummyApplications.clear();
    if(parent)
    {
        for(GraphIterator itr=tmpGraph.begin(); itr!=tmpGraph.end(); itr++)
        {
            auto* app = dynamic_cast<Application*>(*itr);
            if (app && (app->owner() == parent)) {
                dummyApplications.push_back(app);
            }
        }
    }
    else
    {
        for(GraphIterator itr=kbGraph.begin(); itr!=kbGraph.end(); itr++)
        {
            auto* app = dynamic_cast<Application*>(*itr);
            if (app) {
                dummyApplications.push_back(app);
            }
        }
    }

    sort(dummyApplications.begin(), dummyApplications.end(), sortApplication());
    return dummyApplications;
}


const ModulePContainer& KnowledgeBase::getModules(Application* parent)
{
    dummyModules.clear();
    if(parent)
    {
        for(GraphIterator itr=tmpGraph.begin(); itr!=tmpGraph.end(); itr++)
        {
            auto* mod = dynamic_cast<Module*>(*itr);
            if (mod && (mod->owner() == parent)) {
                dummyModules.push_back(mod);
            }
        }
    }
    else
    {
        for(GraphIterator itr=kbGraph.begin(); itr!=kbGraph.end(); itr++)
        {
            auto* mod = dynamic_cast<Module*>(*itr);
            if (mod) {
                dummyModules.push_back(mod);
            }
        }
    }
    sort(dummyModules.begin(), dummyModules.end(), sortModules());
    return dummyModules;
}

//TODO: dummyConnections should be changed to return connections from all
// nested applications recursively
const CnnContainer& KnowledgeBase::getConnections(Application* parent)
{
    dummyConnections.clear();
    if(parent)
    {
        for (int i = 0; i < parent->connectionCount(); i++) {
            dummyConnections.push_back(parent->getConnectionAt(i));
        }
    } else {
        dummyConnections = selconnections;
    }
    //sort(dummyConnections.begin(), dummyConnections.end(), sortConnections());
    return dummyConnections;
}

const ResourcePContainer& KnowledgeBase::getResources(Application* parent)
{
    dummyResources.clear();
    for(GraphIterator itr=kbGraph.begin(); itr!=kbGraph.end(); itr++)
    {
        auto* res = dynamic_cast<Computer*>(*itr);
        if(res)
        {
            bool bHas = false;
            for (auto& dummyResource : dummyResources) {
                if(std::string(dummyResource->getName()) == std::string(res->getName()))
                {
                    bHas = true;
                    break;
                }
            }
            if (!bHas) {
                dummyResources.push_back(res);
            }
        }
    }

    for(GraphIterator itr=tmpGraph.begin(); itr!=tmpGraph.end(); itr++)
    {
        auto* res = dynamic_cast<Computer*>(*itr);
        if(res)
        {
            bool bHas = false;
            for (auto& dummyResource : dummyResources) {
                if(std::string(dummyResource->getName()) == std::string(res->getName()))
                {
                    bHas = true;
                    break;
                }
            }
            if (!bHas) {
                dummyResources.push_back(res);
            }
        }
    }
    sort(dummyResources.begin(), dummyResources.end(), sortResources());
    return dummyResources;
}

const ArbContainer& KnowledgeBase::getArbitrators(Application* parent)
{
    dummyArbitrators.clear();
    if(parent)
    {
        for (int i = 0; i < parent->arbitratorCount(); i++) {
            dummyArbitrators.push_back(parent->getArbitratorAt(i));
        }
    }
    return dummyArbitrators;
}


const InputContainer& KnowledgeBase::getInputCandidates(OutputData* output)
{
    static InputContainer inputs;
    inputs.clear();
    for (GraphIterator itr = kbGraph.begin(); itr != kbGraph.end(); itr++) {
        if ((*itr)->getType() == INPUTD && (*itr)->hasSuc(output)) {
            inputs.push_back(*((InputData*)(*itr)));
        }
    }
    return inputs;
}


const OutputContainer& KnowledgeBase::getOutputCandidates(InputData* input)
{
    static OutputContainer outputs;
    outputs.clear();
    for (int i = 0; i < input->sucCount(); i++) {
        outputs.push_back(*((OutputData*)input->getLinkAt(i).to()));
    }
    return outputs;
}


/**
 * Recursively extend an application to its child applications and modules
 */
bool KnowledgeBase::makeupApplication(Application* application)
{
    ErrorLogger* logger  = ErrorLogger::Instance();
    if (!application) {
        return false;
    }

    if (!resolveAppParameters(application)) {
        return false;
    }

    /**
     * we need to load all child  applications first
     */
    for(int i=0; i<application->iapplicationCount(); i++)
    {
        ApplicationInterface interfaceApp = application->getIapplicationAt(i);
        if(std::string(interfaceApp.getName()) == std::string(application->getName()))
        {
            OSTRINGSTREAM msg;
            msg<<"Application "<<interfaceApp.getName()<<" cannot be called from itself.";
            logger->addWarning(msg);
        }
        else
        {
            auto* repapp = dynamic_cast<Application*>(kbGraph.getNode(interfaceApp.getName()));
            if(!repapp)
            {
                OSTRINGSTREAM msg;
                msg<<"Application "<<interfaceApp.getName()<<" not found.";
                logger->addWarning(msg);
            }
            else
            {

                if (appList.find(std::string(interfaceApp.getName())) == appList.end()) {
                    appList[interfaceApp.getName()] = 1;
                }
                OSTRINGSTREAM newname;
                newname<<application->getName()<<":";
                newname<<interfaceApp.getName()<<":"<<appList[interfaceApp.getName()];

                repapp = replicateApplication(tmpGraph, repapp, newname.str().c_str());

                // setting application base prefix
                repapp->setBasePrefix(interfaceApp.getPrefix());

                // adding applicattion prefix to child application
                if( strlen(application->getPrefix()) )
                {
                    std::string strPrefix = std::string(application->getPrefix()) +
                                       std::string(interfaceApp.getPrefix());
                    interfaceApp.setPrefix(strPrefix.c_str());
                }

                // updating Application with ApplicationInterface
                updateApplication(repapp, &interfaceApp);
                appList[interfaceApp.getName()] = appList[interfaceApp.getName()] + 1;

                //Adding child application as an successor to the application
                tmpGraph.addLink(application, repapp, 0, false);
                repapp->setOwner(application);
                repapp->setParamOverrides(interfaceApp.getAppParameters(), interfaceApp.getAppParametersAsWritten());
                // recursive call to make up child application
                if (!makeupApplication(repapp)) {
                    return false;
                }
            }
        }
    }


    /**
     * loading modules
     */
    //std::map<std::string, int> modList;
    for(int i=0; i<application->imoduleCount(); i++)
    {
        ModuleInterface &mod = application->getImoduleAt(i);
        addIModuleToApplication(application, mod);
    } // end of for loop


    /*
     * updating extera connections with application prefix
     * and connections owner
     */
    for(int i=0; i<application->connectionCount(); i++)
    {
        Connection* cnn = &application->getConnectionAt(i);
        cnn->setOwner(application);
        if(!cnn->isExternalFrom())
        {
            std::string strPort = std::string(application->getPrefix()) + std::string(cnn->from());
            cnn->setFrom(strPort.c_str());
        }

        if(!cnn->isExternalTo())
        {
            std::string strPort = std::string(application->getPrefix()) + std::string(cnn->to());
            cnn->setTo(strPort.c_str());
        }
    }

    /**
     * Some users tend to introduce YARP port dependencies inside application
     * description file. This should be avoided in future; since it is a module
     * by itself requires resources and not the application.
     * However, YARP port dependencies from application description file will
     * not be interpreted as true resource's dependencies and has no effect on
     * decision making of the algorithm.
     */
    if(application->resourcesCount())
    {
        MultiResource mres;
        OSTRINGSTREAM strLabel;
        strLabel<<application->getLabel()<<":MultipleResource";
        mres.setLabel(strLabel.str().c_str());
        mres.setName("MultipleResource");
        mres.setOwner(application);
        for (int i = 0; i < application->resourcesCount(); i++) {
            mres.addResource(application->getResourceAt(i));
        }
        Node* node = tmpGraph.addNode(&mres);
        tmpGraph.addLink(application, node, 0);
    }

    return true;
}

bool KnowledgeBase::setModulePrefix(Module* themodule, const char* szPrefix, bool updateBasePrefix)
{
    __CHECK_NULLPTR(themodule);
    __CHECK_NULLPTR(szPrefix);

    themodule->setPrefix(szPrefix);
    if (updateBasePrefix) {
        themodule->setBasePrefix(szPrefix);
    }

    // updating port's prefix
    // TODO: check if this is required anymore
    /*
    for(int i=0; i<themodule->sucCount(); i++)
    {
        InputData* input = dynamic_cast<InputData*>(themodule->getLinkAt(i).to());
        if(input)
        {
            std::string strPort = std::string(szPrefix) + std::string(input->getPort());
            input->setPort(strPort.c_str());
        }
    }

    for(GraphIterator itr=tmpGraph.begin(); itr!=tmpGraph.end(); itr++)
    {
        if((*itr)->getType() == OUTPUTD)
        {
            OutputData* output = (OutputData*)(*itr);
            Module* producer = dynamic_cast<Module*>(output->getLinkAt(0).to());
            if(producer == themodule)
            {
                std::string strPort = std::string(szPrefix) + std::string(output->getPort());
                output->setPort(strPort.c_str());
            }
        }
    }
    */
    return true;
}

bool KnowledgeBase::setApplicationPrefix(Application* application, const char* szPrefix, bool updateBasePrefix)
{
    __CHECK_NULLPTR(application);
    __CHECK_NULLPTR(szPrefix);

    application->setPrefix(szPrefix);
    if (updateBasePrefix) {
        application->setBasePrefix(szPrefix);
    }

    /**
     * updating nested application's and module's prefixs
     */
    for(int i=0; i<application->sucCount(); i++)
    {
        auto* nestedApp = dynamic_cast<Application*>(application->getLinkAt(i).to());
        if(nestedApp)
        {
            std::string strPrefix = std::string(szPrefix) + std::string(nestedApp->getBasePrefix());
            setApplicationPrefix(nestedApp, strPrefix.c_str(), false);
        }
        else
        {
             auto* themodule = dynamic_cast<Module*>(application->getLinkAt(i).to());
             if(themodule)
             {
                std::string strPrefix = std::string(szPrefix) + std::string(themodule->getBasePrefix());
                setModulePrefix(themodule, strPrefix.c_str(), false);
             }
        }
    }

    /**
     * updating connections with application prefix
     */
    /*
    for(int i=0; i<application->connectionCount(); i++)
    {
        Connection* cnn = &application->getConnectionAt(i);
        if(!cnn->isExternalFrom())
        {
            std::string strPort = std::string(szPrefix) + std::string(cnn->from());
            cnn->setFrom(strPort.c_str());
        }

        if(!cnn->isExternalTo())
        {
            std::string strPort = std::string(szPrefix) + std::string(cnn->to());
            cnn->setTo(strPort.c_str());
        }
    }
    */
    return true;
}

Connection& KnowledgeBase::addConnectionToApplication(Application* application,
                                                      Connection &cnn)
{
    cnn.setOwner(application);
    for(int i=0; i<application->connectionCount(); i++)
    {
        Connection* con = &application->getConnectionAt(i);
        if(*con == cnn)
        {
            *con = cnn;
            return *con;
        }
    }

    selconnections.push_back(cnn);
    return application->addConnection(cnn);
}

Arbitrator& KnowledgeBase::addArbitratorToApplication(Application* application,
                                                      Arbitrator &arb)
{
    arb.setOwner(application);
    for(int i=0; i<application->arbitratorCount(); i++)
    {
        Arbitrator* parb = &application->getArbitratorAt(i);
        if(*parb == arb)
        {
            *parb = arb;
            return *parb;
        }
    }
    return application->addArbitrator(arb);
}



bool KnowledgeBase::updateConnectionOfApplication(Application* application,
                                                  Connection& prev, Connection& con )
{
    __CHECK_NULLPTR(application);

    for(int i=0; i<application->connectionCount(); i++)
    {
        Connection* pcon = &application->getConnectionAt(i);
        if(*pcon == prev)
        {
            *pcon = con;
            break;
        }
    }

    CnnIterator citr;
    for(citr=selconnections.begin(); citr<selconnections.end(); citr++)
    {
        if((*citr) == prev)
        {
            (*citr) = con;
            break;
        }
    }

    return true;
}

bool KnowledgeBase::removeArbitratorFromApplication(Application* application, Arbitrator &arb)
{
    //printf("[%d] %s\n",__LINE__, __PRETTY_FUNCTION__ );
    __CHECK_NULLPTR(application);
    return application->removeArbitrator(arb);
}


bool KnowledgeBase::removeConnectionFromApplication(Application* application, Connection &cnn)
{
    __CHECK_NULLPTR(application);

    CnnIterator citr;
    for(citr=selconnections.begin(); citr<selconnections.end(); citr++)
    {
        if((*citr) == cnn)
        {
            selconnections.erase(citr);
            break;
        }
    }
    return application->removeConnection(cnn);
}

const std::string KnowledgeBase::getUniqueAppID(Application* parent, const char* szAppName)
{
    if (appList.find(std::string(szAppName)) == appList.end()) {
        appList[szAppName] = 1;
    }
    OSTRINGSTREAM newname;
    newname<<parent->getName()<<":";
    newname<<szAppName<<":"<<appList[szAppName];
    return newname.str();
}

Application* KnowledgeBase::addIApplicationToApplication(Application* application,
                                    ApplicationInterface &interfaceApp, bool isNew)
{
    __CHECK_NULLPTR(application);

    Application* repapp = nullptr;

    ErrorLogger* logger  = ErrorLogger::Instance();
    if(std::string(interfaceApp.getName()) == std::string(application->getName()))
    {
        OSTRINGSTREAM msg;
        msg<<"Application "<<interfaceApp.getName()<<" cannot be called from itself.";
        logger->addWarning(msg);
    }
    else
    {
        repapp = dynamic_cast<Application*>(kbGraph.getNode(interfaceApp.getName()));
        if(!repapp)
        {
            OSTRINGSTREAM msg;
            msg<<"Application "<<interfaceApp.getName()<<" not found.";
            logger->addWarning(msg);
        }
        else
        {
            if (appList.find(std::string(interfaceApp.getName())) == appList.end()) {
                appList[interfaceApp.getName()] = 1;
            }
            OSTRINGSTREAM newname;
            newname<<application->getName()<<":";
            newname<<interfaceApp.getName()<<":"<<appList[interfaceApp.getName()];
            repapp = replicateApplication(tmpGraph, repapp, newname.str().c_str());
            // setting application base prefix
            repapp->setBasePrefix(interfaceApp.getPrefix());

            // adding application prefix to child application
            if( strlen(application->getPrefix()) )
            {
                std::string strPrefix = std::string(application->getPrefix()) +
                                   std::string(interfaceApp.getPrefix());
                interfaceApp.setPrefix(strPrefix.c_str());
            }

            // updating Application with ApplicationInterface
            updateApplication(repapp, &interfaceApp);
            appList[interfaceApp.getName()] = appList[interfaceApp.getName()] + 1;

            //Adding child application as an successor to the application
            tmpGraph.addLink(application, repapp, 0, false);
            repapp->setOwner(application);
            repapp->setParamOverrides(interfaceApp.getAppParameters(), interfaceApp.getAppParametersAsWritten());
            // recursive call to make up child application
            if (!makeupApplication(repapp)) {
                removeIApplicationFromApplication(application, repapp->getLabel());
                repapp = nullptr;
            }
        }
    }
    return repapp;
}


Module* KnowledgeBase::addIModuleToApplication(Application* application,
                                               ModuleInterface &mod, bool isNew)
{
    __CHECK_NULLPTR(application);

    Module* themodule;

    if (application->modList.find(std::string(mod.getName())) == application->modList.end()) {
        application->modList[mod.getName()] = 1;
    }
    OSTRINGSTREAM newname;
    newname<<application->getLabel()<<":"<<mod.getName()<<":"<<application->modList[mod.getName()];

    auto* repmod = dynamic_cast<Module*>(kbGraph.getNode(mod.getName()));
    if (repmod) {
        themodule = replicateModule(tmpGraph, repmod, newname.str().c_str());
    } else {
        Module newmod(mod.getName());
        newmod.setLabel(newname.str().c_str());
        themodule = addModuleToGraph(tmpGraph, &newmod);
    }

    mod.setTag(newname.str().c_str());

    // setting themodule base prefix
    themodule->setBasePrefix(mod.getPrefix());

    // adding application prefix to themodule prefix
    if( strlen(application->getPrefix()) )
    {
        std::string strPrefix = std::string(application->getPrefix()) +
                           std::string(mod.getPrefix());
        mod.setPrefix(strPrefix.c_str());
    }

    //updating Module with ModuleInterface
    updateModule(themodule, &mod);
    application->modList[mod.getName()] = application->modList[mod.getName()] + 1;

    // adding themodule's resources to application resource list
    ResourceIterator itr;
    for(itr=mod.getResources().begin();
        itr!=mod.getResources().end(); itr++)
    {
        (*itr).setOwner(themodule);
        application->addResource(*itr);
    }

    //Adding the themodule as an successor to the application
    tmpGraph.addLink(application, themodule, 0, false);
    themodule->setOwner(application);

    if (isNew) {
        application->addImodule(mod);
    }
    return themodule;
}



bool KnowledgeBase::removeIModuleFromApplication(Application* application, const char* szModTag)
{
    __CHECK_NULLPTR(application);

    auto* themodule = dynamic_cast<Module*>(tmpGraph.getNode(szModTag));
    if (themodule) {
        removeModuleFromGraph(tmpGraph, themodule);
    }
    for(int i=0; i<application->imoduleCount(); i++)
    {
        if(strcmp(application->getImoduleAt(i).getTag(), szModTag) == 0)
        {
            application->removeImodule(application->getImoduleAt(i));
            return true;
        }
    }
    return false;
}

//TODO: check if we should free application memory
//
bool KnowledgeBase::removeIApplicationFromApplication(Application* application, const char* szAppTag)
{
    __CHECK_NULLPTR(application);
    auto* app = dynamic_cast<Application*>(tmpGraph.getNode(szAppTag));
    if (!app) {
        return false;
    }

    std::vector<Application*> nestedApps;

    // removing all nested applications recursively
    for(GraphIterator itr=tmpGraph.begin(); itr!=tmpGraph.end(); itr++)
    {
        auto* nestedApp = dynamic_cast<Application*>(*itr);
        if (nestedApp && (nestedApp->owner() == app)) {
            nestedApps.push_back(nestedApp);
        }
    }
    for (auto* nestedApp : nestedApps) {
        removeIApplicationFromApplication(app, nestedApp->getLabel());
    }

    std::vector<Module*> nestedModules;
    std::vector<MultiResource*> nestedResources;

    for(GraphIterator itr=tmpGraph.begin(); itr!=tmpGraph.end(); itr++)
    {
        auto* mod = dynamic_cast<Module*>(*itr);
        if (mod && (mod->owner() == app)) {
            nestedModules.push_back(mod);
        } else {
            auto* res = dynamic_cast<MultiResource*>(*itr);
            if(res && (res->owner() == app))
            {
                nestedResources.push_back(res);
            }
        }
    }
    for (auto* nestedModule : nestedModules) {
        removeModuleFromGraph(tmpGraph, nestedModule);
    }
    for (auto* nestedResource : nestedResources) {
        tmpGraph.removeLink(app, nestedResource);
        tmpGraph.removeNode(nestedResource);
    }

    for(int i=0; i<application->iapplicationCount(); i++)
    {
        if(strcmp(application->getIapplicationAt(i).getName(), szAppTag) == 0)
        {
            application->removeIapplication(application->getIapplicationAt(i));
            break;
        }
    }

    tmpGraph.removeLink(application, app);
    tmpGraph.removeNode(app);
    return true;
}



GenericResource* KnowledgeBase::findResByName(Graph& graph, const char* szName)
{
    for(GraphIterator itr=graph.begin(); itr!=graph.end(); itr++)
    {
        auto* res = dynamic_cast<GenericResource*>(*itr);
        if (res) {
            if (std::string(res->getName()) == std::string(szName)) {
                return res;
            }
        }
    }
    return nullptr;
}


InputData* KnowledgeBase::findInputByPort(Graph& graph, const char* szPort)
{
    for(GraphIterator itr=graph.begin(); itr!=graph.end(); itr++)
    {
        if((*itr)->getType() == INPUTD )
        {
            auto* input = (InputData*)(*itr);
            if (compareString(input->getPort(), szPort)) {
                return input;
            }
        }
    }
    return nullptr;
}


OutputData* KnowledgeBase::findOutputByPort(Graph& graph, const char* szPort)
{
    for(GraphIterator itr=graph.begin(); itr!=graph.end(); itr++)
    {
        if((*itr)->getType() == OUTPUTD)
        {
            auto* output = (OutputData*)(*itr);
            if (compareString(output->getPort(), szPort)) {
                return output;
            }
        }
    }
    return nullptr;
}

bool KnowledgeBase::reasolveDependency(const char* szAppName,
                    bool bAutoDependancy, bool bSilent)
{
    ErrorLogger* logger = ErrorLogger::Instance();
    auto* app = dynamic_cast<Application*>(kbGraph.getNode(szAppName));
    if(!app)
    {
        OSTRINGSTREAM msg;
        msg<<"Application "<<std::string(szAppName)<<" not found.";
        logger->addError(msg.str().c_str());
        mainApplication = nullptr;
        return false;
    }

    return reasolveDependency(app, bAutoDependancy, bSilent);
}

bool KnowledgeBase::reasolveDependency(Application* app,
                    bool bAutoDependancy, bool bSilent)
{
    ErrorLogger* logger = ErrorLogger::Instance();

    if(!kbGraph.hasNode(app))
    {
        OSTRINGSTREAM msg;
        msg<<"Application "<<app->getName()<<" not found.";
        logger->addError(msg.str().c_str());
        mainApplication = nullptr;
        return false;
    }

    tmpGraph.clear();

    // removing double nodes
    selconnections.clear();
    selmodules.clear();
    selapplications.clear();
    selresources.clear();

    // Adding application to tmpGraph
    mainApplication = replicateApplication(tmpGraph,
                                            app,
                                            app->getLabel());

    //internally used by makeup application and addIApplicationToApplication
    appList.clear();
    // extend application to its child applications and modules
    if(!makeupApplication(mainApplication))
    {
        mainApplication = nullptr;
        return false;
    }

    // Adding all resources which are providers to tmpGraph
    // providers are those with no owner.
    for (GraphIterator itr = kbGraph.begin(); itr != kbGraph.end(); itr++) {
        if(dynamic_cast<GenericResource*>(*itr))
        {

            if (!dynamic_cast<GenericResource*>(*itr)->owner()) {
                replicateResource(tmpGraph,
                                  (GenericResource*)(*itr),
                                  (*itr)->getLabel());
            }
        }
    }

    // make resources links
    makeResourceLinks(tmpGraph);

    ResourcePContainer resources;
    ModulePContainer modules;
    ApplicaitonPContainer applications;
    CnnContainer connections;
    tmpGraph.setSatisfied(false);
    bool ret = reason(&tmpGraph, mainApplication,
                      applications, modules, resources, connections,
                      bAutoDependancy, bSilent);

    for(auto& resource : resources)
    {
       auto* mres = dynamic_cast<MultiResource*>(resource);
       if(mres)
       {
           for(int i=0; i<mres->resourceCount(); i++)
           {
                auto* yres = dynamic_cast<ResYarpPort*>(&mres->getResourceAt(i));
                if (yres && (find(selresources.begin(), selresources.end(), yres) == selresources.end())) {
                    selresources.push_back(yres);
                }

                // adding ResYarpPort from modules dependencies
                /*
                Computer* comp = dynamic_cast<Computer*>(&mres->getResourceAt(i));
                if(comp)
                {
                    for(int j=0; j<comp->peripheralCount(); j++)
                    {
                        ResYarpPort* yres = dynamic_cast<ResYarpPort*>(&comp->getPeripheralAt(j));
                        if(yres && (find(selresources.begin(), selresources.end(), yres)
                            == selresources.end()))
                            selresources.push_back(yres);
                    }

                }*/
           }
       }
       else
       {
           if (find(selresources.begin(), selresources.end(), resource)
               == selresources.end()) {
               selresources.push_back(resource);
           }
       }
    }

    for(auto& themodule : modules)
    {
        if (find(selmodules.begin(), selmodules.end(), themodule)
            == selmodules.end()) {
            selmodules.push_back(themodule);
        }
    }

    for(auto& application : applications)
    {
        if (find(selapplications.begin(), selapplications.end(), application)
            == selapplications.end()) {
            selapplications.push_back(application);
        }
    }


    selconnections = connections;

    /*
    cout<<"Modules: "<<endl;
    for(ModulePIterator mod = selmodules.begin(); mod != selmodules.end(); mod++)
        cout<<(*mod)->getName()<<" on "<<(*mod)->getHost()<<endl;

    cout<<"Resources: "<<endl;
    for(ResourcePIterator res = selresources.begin(); res != selresources.end(); res++)
        cout<<(*res)->getName()<<endl;

    cout<<"Connections: "<<endl;
    for(CnnIterator con = selconnections.begin(); con != selconnections.end(); con++)
        cout<<(*con).from()<<", "<<(*con).to()<<endl;
    */

    /*
    if(bAutoDependancy)
    {
        updateNodesLink(tmpGraph, NODELINK_DEEP);

        if(!checkConsistency())
        {
            logger->addError("Knowledge base is not consistent.");
            return false;
        }
    }
    else
        updateNodesLink(tmpGraph, NODELINK_SUPERFICIAL);


    // updating extra node links
    updateExtraLink(tmpGraph, &selconnections);

    tmpGraph.setSatisfied(false);
    if(!bestDependancyPath(application, &selnodes, bAutoDependancy))
    {
        logger->addError("No solution found.");
        return false;
    }

    NodePVIterator itr;
    for(itr=selnodes.begin(); itr!=selnodes.end(); itr++)
    {
        if((*itr)->getType() == MODULE)
        {
            if(find(selmodules.begin(), selmodules.end(),
                (Module*)(*itr)) == selmodules.end())
                selmodules.push_back((Module*)(*itr));
        }
    }

    OutputData* from = NULL;
    InputData* to = NULL;
    for(itr=selnodes.begin(); itr!=selnodes.end(); itr++)
    {
        if((*itr)->getType() == INPUTD)
                to = (InputData*)(*itr);
        if((*itr)->getType() == OUTPUTD)
            from = (OutputData*)(*itr);
        if(from && to)
        {
            Connection cnn(from->getPort(), to->getPort(),
                            from->getCarrier());
            if(find(selconnections.begin(), selconnections.end(),
                    cnn) == selconnections.end())
            {
                cnn.setPriority(to->withPriority());
                cnn.setOwner(findOwner(tmpGraph, to));
                selconnections.push_back(cnn);
            }
            from = NULL;
            to = NULL;
        }
    }

    for(itr=selnodes.begin(); itr!=selnodes.end(); itr++)
    {
        if((*itr)->getType() == RESOURCE)
        {
            if(find(selresources.begin(), selresources.end(),
                (ResYarpPort*)(*itr)) == selresources.end())
                selresources.push_back((ResYarpPort*)(*itr));
        }
    }
    */
    return ret;
}


bool KnowledgeBase::updateApplication(Application* app,
                            ApplicationInterface* iapp )
{
    __CHECK_NULLPTR(app);
    __CHECK_NULLPTR(iapp);

    if (strlen(iapp->getPrefix())) {
        app->setPrefix(iapp->getPrefix());
    }
    app->setModelBase(iapp->getModelBase());
    return true;
}

/**
 * Replaces the application parameters ($PAR{...}) used by the application
 * with their values
 */
bool KnowledgeBase::resolveAppParameters(Application* application)
{
    __CHECK_NULLPTR(application);

    ParamResolver::NameSet used;
    ParamResolver::ParamMap values;
    std::string error;

    bool ok = forEachParamText(application, [&used, &error](std::string& text) {
                  return ParamResolver::collect(text, used, error);
              }, error)
           && ParamResolver::merge(used, application->getParamDefaults(), application->getParamOverrides(), values, error)
           && forEachParamText(application, [&values, &error](std::string& text) {
                  std::string resolved;
                  if (!ParamResolver::resolve(text, values, resolved, error)) {
                      return false;
                  }
                  text = resolved;
                  return true;
              }, error);

    if (ok && !used.empty()) {
        // as done when loading the application, connections whose ports are
        // dependencies of the application are external (i.e. not prefixed):
        // ports that match only once resolved are checked here
        for (int i = 0; i < application->connectionCount(); i++) {
            Connection& cnn = application->getConnectionAt(i);
            for (int j = 0; j < application->resourcesCount(); j++) {
                ResYarpPort& res = application->getResourceAt(j);
                if (compareString(res.getPort(), cnn.from())) {
                    cnn.setFromExternal(true);
                }
                if (compareString(res.getPort(), cnn.to())) {
                    cnn.setToExternal(true);
                }
            }
        }
    }

    if (!ok) {
        OSTRINGSTREAM msg;
        msg << "Application " << application->getName() << " (" << application->getXmlFile() << "): " << error;
        ErrorLogger::Instance()->addError(msg);
    }
    application->setUsesAppParameters(!used.empty() || !application->getParamDefaults().empty());
    return ok;
}

bool KnowledgeBase::updateModule(Module* themodule, ModuleInterface* imod )
{
    __CHECK_NULLPTR(themodule);
    __CHECK_NULLPTR(imod);

    if(strlen(imod->getHost()))
    {
        themodule->setHost(imod->getHost());
        themodule->setForced(true);
    }

    if (strlen(imod->getParam())) {
        themodule->setParam(imod->getParam());
    }
    if (imod->getRank() > 0) {
        themodule->setRank(imod->getRank());
    }
    if (strlen(imod->getBroker())) {
        themodule->setBroker(imod->getBroker());
    }
    if (strlen(imod->getStdio())) {
        themodule->setStdio(imod->getStdio());
    }
    if (strlen(imod->getWorkDir())) {
        themodule->setWorkDir(imod->getWorkDir());
    }
    if (strlen(imod->getDisplay())) {
        themodule->setDisplay(imod->getDisplay());
    }
    if (strlen(imod->getEnvironment())) {
        themodule->setEnvironment(imod->getEnvironment());
    }
    themodule->setPostExecWait(imod->getPostExecWait());
    themodule->setPostStopWait(imod->getPostStopWait());
    themodule->setModelBase(imod->getModelBase());


    // updating themodule prefix
    if (strlen(imod->getPrefix())) {
        setModulePrefix(themodule, imod->getPrefix(), false);
    }
    return true;
}

/*
 * Replicate a module from graph to tmpgraph
 */
Module* KnowledgeBase::replicateModule(Graph& graph,
                        Module* themodule, const char* szLabel)
{
    __CHECK_NULLPTR(themodule);
    auto* newmod = (Module*) themodule->clone();
    newmod->setLabel(szLabel);
    newmod->setBasePrefix(themodule->getPrefix());
    newmod->removeAllSuc();
    if(!addModuleToGraph(graph, newmod))
    {
        delete newmod;
        return nullptr;
    }

    delete newmod;
    return (Module*)graph.getNode(szLabel);
}


/*
 * Replicate an application from graph to tmpgraph
 */
Application* KnowledgeBase::replicateApplication(Graph& graph,
                            Application* app, const char* szLabel)
{
    __CHECK_NULLPTR(app);
    auto* newapp = (Application*) app->clone();
    newapp->setLabel(szLabel);
    newapp->setBasePrefix(app->getPrefix());
    newapp->removeAllSuc();
    /*Adding new application to the graph */
    auto* application = (Application*)graph.addNode(newapp);
    delete newapp;
    return application;
}


/*
 * Replicate a resource from graph to tmpgraph
 */
GenericResource* KnowledgeBase::replicateResource(Graph& graph,
                            GenericResource* res, const char* szLabel)
{
    __CHECK_NULLPTR(res);
    auto* newres = (GenericResource*) res->clone();
    newres->setLabel(szLabel);
    newres->removeAllSuc();
    /*Adding new resource to the graph */
    auto* resource = (GenericResource*)graph.addNode(newres);
    delete newres;
    return resource;
}


Module* KnowledgeBase::addModuleToGraph(Graph& graph, Module* themodule)
{
    ErrorLogger* logger  = ErrorLogger::Instance();

    if (!moduleCompleteness(themodule)) {
        return nullptr;
    }

    /*Adding themodule to the graph */
    if (!(themodule = (Module*)graph.addNode(themodule))) {
        return nullptr;
    }

    /* Adding inputs nodes to the graph*/
    for(int i=0; i<themodule->inputCount(); i++)
    {
        InputData* input = &(themodule->getInputAt(i));
        input->setLabel(createDataLabel(themodule->getLabel(),
                                        input->getPort(), ":I"));
        input->setOwner(themodule);
        if ((input = (InputData*)graph.addNode(input))) {
            graph.addLink(themodule, input, 0,
                        !(input->isRequired()));
        } else {
            input = &(themodule->getInputAt(i));
            themodule->removeInput(*input);
            OSTRINGSTREAM msg;
            msg<<"Input ";
            msg<<createDataLabel(themodule->getLabel(),
                                input->getPort(), ":I");
            msg<<" already exists.";
            logger->addWarning(msg);
        }
    }

    /* Adding output nodes to the graph*/
    for(int i=0; i<themodule->outputCount(); i++)
    {
        OutputData* output = &(themodule->getOutputAt(i));
        output->setLabel(createDataLabel(themodule->getLabel(),
                                        output->getPort(), ":O"));
        output->setOwner(themodule);
        if ((output = (OutputData*)graph.addNode(output))) {
            graph.addLink(output, themodule, 0);
        } else {
            output = &(themodule->getOutputAt(i));
            themodule->removeOutput(*output);
            OSTRINGSTREAM msg;
            msg<<"Output ";
            msg<<createDataLabel(themodule->getLabel(),
                                output->getPort(), ":O");
            msg<<" already exists.";
            logger->addWarning(msg);
        }
    }

    /* Adding resources to the graph
     * all multiple resources will be add as single MultiResource entity
     */
    MultiResource mres;
    OSTRINGSTREAM strLabel;
    strLabel<<themodule->getLabel()<<":MultipleResource";
    mres.setLabel(strLabel.str().c_str());
    mres.setName("MultipleResource");
    mres.setOwner(themodule);
    for (int i = 0; i < themodule->resourceCount(); i++) {
        mres.addResource(themodule->getResourceAt(i));
    }
    Node* node = graph.addNode(&mres);
    graph.addLink(themodule, node, 0);

    return themodule;
}

bool KnowledgeBase::saveApplication(AppSaver* appSaver, Application* application)
{
    // updating iApplication
    application->removeAllIapplications();
    for(GraphIterator itr=tmpGraph.begin(); itr!=tmpGraph.end(); itr++)
    {
        auto* embApp = dynamic_cast<Application*>(*itr);
        if(embApp && (embApp != application) && (embApp->owner() == application))
        {
            ApplicationInterface iapp(embApp->getName());
            iapp.setPrefix(embApp->getBasePrefix());
            for (const auto& param : embApp->getParamOverridesAsWritten()) {
                iapp.addAppParameter(param.first, param.second);
            }
            if (embApp->getModel()) {
                iapp.setModelBase(*embApp->getModel());
            } else {
                iapp.setModelBase(embApp->getModelBase());
            }
            application->addIapplication(iapp);
        }
    }

    //updating imodules
    application->removeAllImodules();
    for(GraphIterator itr=tmpGraph.begin(); itr!=tmpGraph.end(); itr++)
    {
        auto* themodule = dynamic_cast<Module*>(*itr);
        if(themodule && (themodule->owner() == application))
        {
            ModuleInterface imod(themodule);
            imod.setPrefix(themodule->getBasePrefix());
            application->addImodule(imod);
        }
    }

    // updating connections modelBase with Model if exists
    for(int i=0; i<application->connectionCount(); i++)
    {
        Connection* pcon = &application->getConnectionAt(i);
        if (pcon->getModel()) {
            pcon->setModelBase(*pcon->getModel());
        }
    }

    // updating arbitrators modelBase with Model if exists
    for(int i=0; i<application->arbitratorCount(); i++)
    {
        Arbitrator* parb = &application->getArbitratorAt(i);
        if (parb->getModel()) {
            parb->setModelBase(*parb->getModel());
        }
    }

    return appSaver->save(application);
}

bool KnowledgeBase::removeModuleFromGraph(Graph& graph, Module* mod)
{

    // removing inputs and outputs and resource
    GraphIterator itr=graph.begin();

        while(itr!=graph.end())
        {
            auto* input = dynamic_cast<InputData*>(*itr);
            if(input && (input->owner() == mod))
            {
                graph.removeNode(input);
                itr=graph.begin();
            }
            else
            {
                auto* output = dynamic_cast<OutputData*>(*itr);
                if(output && (output->owner() == mod))
                {
                    graph.removeNode(output);
                    itr=graph.begin();
                }
                else
                {
                    auto* res = dynamic_cast<MultiResource*>(*itr);
                    if(res && (res->owner() == mod))
                    {
                         graph.removeNode(res);
                         itr=graph.begin();
                    } else {
                        itr++;
                    }
                }
            }
            //itr++;
        }

    // removing module
    return graph.removeNode(mod);
}


bool KnowledgeBase::moduleCompleteness(Module* themodule)
{
    ErrorLogger* logger  = ErrorLogger::Instance();

    /* Checking themodule name */
    if(strlen(themodule->getName()) == 0)
    {
        logger->addWarning("Module has no name.");
        return false;
    }

    /* Checking inputs name and port */
    for(int i=0; i<themodule->inputCount(); i++)
    {
        const char* szType = themodule->getInputAt(i).getName();
        const char* szPort = themodule->getInputAt(i).getPort();
        if (!strlen(szType)) {
            logger->addWarning(std::string(themodule->getName()) + std::string(" has an input with no type."));
        }
        if (!strlen(szPort)) {
            logger->addWarning(std::string(themodule->getName()) + std::string(" has an input with no port."));
        }
    }

    /* Checking outputs name and port */
    for(int i=0; i<themodule->outputCount(); i++)
    {
        const char* szType = themodule->getOutputAt(i).getName();
        const char* szPort = themodule->getOutputAt(i).getPort();
        if (!strlen(szType)) {
            logger->addWarning(std::string(themodule->getName()) + std::string(" has an output with no type."));
        }
        if (!strlen(szPort)) {
            logger->addWarning(std::string(themodule->getName()) + std::string(" has an output with no port."));
        }
    }
    return true;
}


Module* KnowledgeBase::findOwner(Graph& graph, InputData* input)
{
    for(GraphIterator itr=graph.begin(); itr!=graph.end(); itr++)
    {
        if((*itr)->getType() == MODULE)
        {
            auto* themodule = (Module*)(*itr);
            for(int i=0; i<themodule->sucCount(); i++)
            {
                Link l = themodule->getLinkAt(i);
                if ((InputData*)l.to() == input) {
                    return themodule;
                }
            }
        }
    }
    return nullptr;
}


/*
void KnowledgeBase::updateExtraLink(Graph& graph, CnnContainer* connections)
{
    // update graph with external connection
    CnnIterator itrC;
    for(itrC=connections->begin(); itrC!=connections->end(); itrC++)
    {
        Connection cnn = (*itrC);

        GenericResource* res = findResByName(graph, cnn.from());
        OutputData* output = findOutputByPort(graph, cnn.from());
        InputData* input = findInputByPort(graph, cnn.to());
        if(res && input)
        {
            res->setOwner(findOwner(graph, input));
            (*itrC).setOwner(findOwner(graph, input));
            input->addSuc(res, 0.0);
        }
        else if(output && input)
        {
            (*itrC).setOwner(findOwner(graph, input));
            input->addSuc(output, 0.0);
        }
    }
}
*/

void KnowledgeBase::updateNodesLink(Graph& graph, int level)
{
    /**
     * link inputs to relevant outputs and resources
     */
    for(GraphIterator itr=graph.begin(); itr!=graph.end(); itr++)
    {
        if((*itr)->getType() == INPUTD)
        {
            auto* input = (InputData*)(*itr);
            /**
             * adding resources to the relevant inputs
             */
            for(GraphIterator itr2=graph.begin(); itr2!=graph.end(); itr2++)
            {
                if((*itr2)->getType() == RESOURCE)
                {
                    auto* res = (ResYarpPort*)(*itr2);
                    if (compareString(res->getName(), input->getName())) {
                        graph.addLink(input, res, 0.0, false);
                    }
                }
            }

            /**
             * adding relevant outputs to inputs
             */
            if (level == NODELINK_DEEP) {
                linkToOutputs(graph, input);
            }
        }
    }
}

void KnowledgeBase::updateResourceWeight(Graph& graph,
                                        GenericResource* resource, float weight)
{
    for(GraphIterator itr=graph.begin(); itr!=graph.end(); itr++)
    {
        for (int i = 0; i < (*itr)->sucCount(); i++) {
            if ((*itr)->getLinkAt(i).to() == resource) {
                (*itr)->getLinkAt(i).setWeight(weight);
            }
        }
    }

}

void KnowledgeBase::makeResourceLinks(Graph& graph)
{
    /**
     * link inputs to relevant outputs and resources
     */
    for(GraphIterator itr=graph.begin(); itr!=graph.end(); itr++)
    {
        auto* resource = dynamic_cast<GenericResource*>(*itr);
        if(resource && resource->owner())
        {
            resource->removeAllSuc();
            auto* themodule = dynamic_cast<Module*>(resource->owner());
            if(themodule && themodule->getForced())
            {
                // we should create a provider resource with host name and
                // connect it to resource
                GenericResource* provider = findResByName(graph, themodule->getHost());
                if(!provider)
                {
                    Computer comp;
                    comp.setLabel(themodule->getHost());
                    comp.setName(themodule->getHost());
                    provider = (GenericResource*) graph.addNode(&comp);
                }
                float w = 0.0;
                if (dynamic_cast<Computer*>(provider)) {
                    w = calculateLoad((Computer*)provider);
                }
                graph.addLink(resource, provider, w, false);
            }
            else if((themodule && !themodule->getForced()))
            {
                // linking resource providers to the relevant resources
                for(GraphIterator itr2=graph.begin(); itr2!=graph.end(); itr2++)
                {
                    auto* provider = dynamic_cast<GenericResource*>(*itr2);
                    if (provider && !provider->owner()) {
                        if(provider->satisfy(resource))
                        {
                            float w = 0.0;
                            if (dynamic_cast<Computer*>(provider)) {
                                w = calculateLoad((Computer*)provider);
                            }
                            graph.addLink(resource, provider, w, false);
                        }
                    }
                }
            }
        }
    }
}


float KnowledgeBase::calculateLoad(Computer* comp)
{
    LoadAvg load = comp->getProcessor().getCPULoad();
    int siblings = comp->getProcessor().getSiblings();
    if (siblings == 0) {
        siblings = 1;
    }
    //cout<<comp->getName()<<": "<<load.loadAverage1<<", "<<load.loadAverage5<<", "<<load.loadAverage15;
    //cout<<" ("<<siblings<<")"<<endl;
    auto lavg = (float)((load.loadAverage1*15.0 +
                         load.loadAverage5*10.0 +
                         load.loadAverage15*1.0) / 26.0);
    return (lavg/(float)siblings);
}


void KnowledgeBase::linkToOutputs(Graph& graph, InputData* input)
{
    for(GraphIterator itr=graph.begin(); itr!=graph.end(); itr++)
    {
        if((*itr)->getType() == OUTPUTD)
        {
            auto* output = (OutputData*)(*itr);
            auto* producer = (Module*)output->getLinkAt(0).to();
            if (compareString(output->getName(), input->getName())
                && (producer != findOwner(graph, input))) {
                graph.addLink(input, output, (float)getProducerRank(graph, output), !input->isRequired());
            }
        }
    }
}

/**
 * Notice that KB is generated in such way that each OutputData is
 * connected to only one Module.
 */
int KnowledgeBase::getProducerRank(Graph& graph, OutputData* output)
{
    if(output->sucCount())
    {
        auto* themodule = (Module*)output->getLinkAt(0).to();
        return themodule->getRank();
    }
    return 0;
}


bool KnowledgeBase::checkConsistency()
{
    //ErrorLogger* logger  = ErrorLogger::Instance();

    /**
     *  check whether there is at least one application
     */
    /*
     if(!application)
     {
         logger->addError("No application found.");
         return false;
     }
     */

    /**
     *  check whether any modules are listed in the application
     *  any application should have at list one module
     */
    /*
     if(application->isLeaf())
     {
         logger->addWarning("Empty application.");
         //return false;
     }
     */
    return true;
}

Node* KnowledgeBase::getNode(std::string appName)
{
    return kbGraph.getNode(appName.c_str());
}

bool KnowledgeBase::constrainSatisfied(Node* node,
                                       bool bAutoDependancy,
                                       bool bSilent)
{
    ErrorLogger* logger  = ErrorLogger::Instance();

    // if it's a dependency resource with no provider
    auto* resource = dynamic_cast<GenericResource*>(node);
    if(resource && resource->isLeaf() &&
       dynamic_cast<Module*>(resource->owner()))
    {
        if(!bSilent)
        {
            OSTRINGSTREAM msg;
            msg<<"Some resource dependencies of ";
            msg<<dynamic_cast<Module*>(resource->owner())->getName();
            msg<<" are not satisfied.";
            logger->addWarning(msg);
        }
        return false;
    }

    return true;
}

/*
bool KnowledgeBase::constrainSatisfied(Node* node, bool bAutoDependancy)
{
    ErrorLogger* logger  = ErrorLogger::Instance();

    switch(node->getType()) {
        case INPUTD: {
            if( ((InputData*)node)->isRequired() && node->isLeaf() )
            {
                OSTRINGSTREAM msg;
                msg<<"Unsatisfied constrain. ";
                msg<<node->getLabel()<<" has no output candidate!";
                logger->addWarning(msg);
                if(bAutoDependancy)
                    return false;
            }
            break;
        }
        default:
            break;
    };
    return true;
}
*/


bool KnowledgeBase::reason(Graph* graph, Node* initial,
                                 ApplicaitonPContainer &applications,
                                 ModulePContainer &modules,
                                 ResourcePContainer &resources,
                                 CnnContainer &connections,
                                 bool bAutoDependancy, bool bSilent)
{
    if(!constrainSatisfied(initial, bAutoDependancy, bSilent))
    {
        /* if it's a resource dependency */
        auto* resource = dynamic_cast<GenericResource*>(initial);
        if (resource && resource->owner()) {
            resources.push_back(resource);
        }
        return false;
    }

    if(initial->isLeaf())
    {
        // adding resource
        if (dynamic_cast<GenericResource*>(initial)) {
            resources.push_back(dynamic_cast<GenericResource*>(initial));
        }

        // adding connections
        auto* application = dynamic_cast<Application*>(initial);
        if(application)
        {
            applications.push_back(application);
            for (int i = 0; i < application->connectionCount(); i++) {
                connections.push_back(application->getConnectionAt(i));
            }
        }
        initial->setSatisfied(true);
        initial->setVisited(false);
        return true;
    }

    /* now we are visiting this node */
    initial->setVisited(true);
    bool bPathFound = false;

    Link* candidateLink = nullptr;
    float weight = -1.0;

    for(int i=0; i<initial->sucCount(); i++)
    {
        Link l = initial->getLinkAt(i);
        Node* current  = l.to();

        /* we are not interested in virtual links
         * and we are not meeting a visited node to avoid looping
         */
        if(!l.isVirtual() && !current->isVisited())
        {
            ModulePContainer subModules;
            ApplicaitonPContainer subApplications;
            ResourcePContainer subResources;
            CnnContainer subConnections;
            bool ret = reason(graph, current,
                              subApplications, subModules, subResources, subConnections,
                              bAutoDependancy, bSilent);
            if (ret) {
                bPathFound = true;
            } else if (dynamic_cast<Application*>(initial) || dynamic_cast<Module*>(initial)) {
                bPathFound = false;
            }

            /* we meet a conjunctive node and we need to copy all the
             *  selected successors
             */
            if (dynamic_cast<Application*>(initial) ||
                dynamic_cast<Module*>(initial))
            {
                applications.insert(applications.end(), subApplications.begin(), subApplications.end());
                modules.insert(modules.end(), subModules.begin(), subModules.end());
                resources.insert(resources.end(), subResources.begin(), subResources.end());
                connections.insert(connections.end(), subConnections.begin(), subConnections.end());
            }

            /* A disjunctive node; we should choose the best path */
            else if((weight<0.0) || (l.weight() < weight))
            {
                weight = l.weight();
                candidateLink = &initial->getLinkAt(i);
                modules = subModules;
                applications = subApplications;
                resources = subResources;
                connections = subConnections;
            }

        }
    } // end for

    /* if it's a resource dependency with a solution */
    auto* resource = dynamic_cast<GenericResource*>(initial);
    if(resource && resource->owner() && candidateLink)
    {
        auto* themodule = dynamic_cast<Module*>(resource->owner());
        auto* provider = dynamic_cast<GenericResource*>(candidateLink->to());
        if(themodule && provider)
        {
            // setting themodule's host property
            themodule->setHost(provider->getName());

            // we need to update the weight of all links to the selected provider
            // with load balancer tunning value;
            // It will help for better load distribution among nodes
            auto* comp = dynamic_cast<Computer*>(provider);
            float default_tunning = 0.1F;
            if (comp && (comp->getProcessor().getSiblings() > 0)) {
                default_tunning = 1.0F / (float)comp->getProcessor().getSiblings();
            }
            float tunner = (themodule->getRank()<10)? default_tunning : (float)themodule->getRank()/100.0F;
            updateResourceWeight(*graph, provider, candidateLink->weight()+tunner);
        }
        resources.push_back(resource);
    }

    /* adding current themodule to the modules list.*/
    if (dynamic_cast<Module*>(initial)) {
        modules.push_back(dynamic_cast<Module*>(initial));
    }

    /* we should add all the connections */
    auto* application = dynamic_cast<Application*>(initial);
    if(application)
    {
        applications.push_back(dynamic_cast<Application*>(initial));
        for (int i = 0; i < application->connectionCount(); i++) {
            connections.push_back(application->getConnectionAt(i));
        }
    }
    initial->setSatisfied(bPathFound);
    initial->setVisited(false);
    return bPathFound;
}


const char* KnowledgeBase::createDataLabel(const char* modlabel,
                                           const char* port,
                                           const char* postfix)
{
    static std::string name;
    name.clear();
    name = std::string(modlabel) + std::string(port);
    if (postfix) {
        name += std::string(postfix);
    }
    return name.c_str();
}
