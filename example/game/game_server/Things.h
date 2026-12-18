/*
 * SPDX-FileCopyrightText: 2006-2021 Istituto Italiano di Tecnologia (IIT)
 * SPDX-FileCopyrightText: 2006-2010 RobotCub Consortium
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef THINGS_H
#define THINGS_H

#include <map>

#include "Matrix.h"
#include "Thing.h"


typedef std::map<ID, Thing> hthing;

class Things {
public:
    hthing things;
    hid created;
    hid destroyed;
    ID at;
    static const ID theta;
    Thing null_thing;

    Things() {
        at = theta;
    }

    static bool isFluid(ID x) {
        return x.asInt32()>=theta.asInt32();
    }

    ID create() {
        // could also reuse
        ID result = at;
        created.insert(at);
        things.emplace(at, Thing());
        at = at.asInt32()+1;
        return result;
    }

    ID create(ID nat) {
        // could also reuse
        created.insert(nat);
        things.emplace(nat, Thing());
        getThing(nat).setID(nat);
        return nat;
    }

    Thing& getThing(ID x) {
        auto it = things.find(x);
        if (it != things.end()) {
            return it->second;
        }
        return null_thing;
    }

    bool isThing(ID x) const {
        return things.find(x) != things.end();
    }

    void destroy(ID x) {
        // prepare for reuse
        things.erase(x);
        created.erase(x);
        destroyed.insert(x);
    }

    bool isDestroyed(ID x) const {
        return destroyed.find(x) != destroyed.end();
    }

    void update() {
        hid remove;
        for (const auto& id : created) {
            Thing& thing = getThing(id);

            thing.update();

            if(!thing.isAlive()) {
                // remove.insert(id); // for now, don't do this
                // Players automatically expire from arena when client killed
            }
        }
        for (const auto& id : remove) {
            destroy(id);
        }

    }
};



#endif
