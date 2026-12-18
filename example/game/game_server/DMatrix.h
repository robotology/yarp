/*
 * SPDX-FileCopyrightText: 2006-2021 Istituto Italiano di Tecnologia (IIT)
 * SPDX-FileCopyrightText: 2006-2010 RobotCub Consortium
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef DMATRIX_H
#define DMATRIX_H

#include <map>

#include "ID.h"

typedef std::map<ID, double> hdline;
typedef std::map<ID, hdline> hdmatrix;

class DMatrix {
private:
    hdmatrix matrix;
public:
    double get(ID x, ID y) const {
        auto row = matrix.find(y);
        if (row != matrix.end()) {
            auto cell = row->second.find(x);
            if (cell != row->second.end()) {
                return cell->second;
            }
        }
        return 0;
    }

    void set(ID x, ID y, double val) {
        matrix[y][x] = val;
    }
};

#endif
