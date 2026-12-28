/*
 * SPDX-FileCopyrightText: 2006-2021 Istituto Italiano di Tecnologia (IIT)
 * SPDX-FileCopyrightText: 2006-2010 RobotCub Consortium
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef MATRIX_H
#define MATRIX_H

#include <cstdio>
#include <fstream>
#include <map>
#include <set>
#include <string>

#include "ID.h"

typedef std::map<ID, ID> hline;
typedef std::set<ID> hid;
typedef std::map<ID, hline> hmatrix;

class Matrix {
private:
    hmatrix matrix;
public:
    ID get(ID x, ID y) const {
        auto row = matrix.find(y);
        if (row != matrix.end()) {
            auto cell = row->second.find(x);
            if (cell != row->second.end()) {
                return cell->second;
            }
        }
        return ID(0);
    }

    void set(ID x, ID y, ID val) {
        matrix[y][x] = val;
    }

    void save() {
        std::ofstream fout("/tmp/index.txt");
        hid ids;
        for (const auto& row : matrix) {
            ID y = row.first;
            for (const auto& cell : row.second) {
                ID x = cell.first;
                ID v = cell.second;
                printf("(%ld,%ld) = %ld\n",x.asInt32(),y.asInt32(),v.asInt32());
                fout << "piece " << x.asInt32() << " " << y.asInt32() << " " <<
                    v.asInt32() << std::endl;
                ids.insert(v);
            }
        }
        for (const auto& v : ids) {
            printf("need state for id %ld\n", v.asInt32());

            std::string fname = "/tmp/" + std::to_string(v.asInt32()) + ".txt";

            fout << "state " << v.asInt32() << " " << fname << std::endl;

            std::ofstream fout2(fname);
            fout2 << "id " << v.asInt32() << std::endl;
        }
    }
};

#endif
