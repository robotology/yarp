/*
 * SPDX-FileCopyrightText: 2026-2026 Istituto Italiano di Tecnologia (IIT)
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include <yarp/eigen/Eigen.h>
#include <yarp/sig/Matrix.h>
#include <yarp/sig/Vector.h>

#include <type_traits>
#include <utility>

#include <catch2/catch_amalgamated.hpp>
#include <harness.h>

using namespace yarp::sig;
using yarp::eigen::toEigen;

using RowMajorMatrixXd = Eigen::Matrix<double, Eigen::Dynamic, Eigen::Dynamic, Eigen::RowMajor>;

// toEigen() must return non-owning maps, const-correct for const inputs.
static_assert(std::is_same_v<decltype(toEigen(std::declval<Vector&>())), Eigen::Map<Eigen::VectorXd>>);
static_assert(std::is_same_v<decltype(toEigen(std::declval<const Vector&>())), Eigen::Map<const Eigen::VectorXd>>);
static_assert(std::is_same_v<decltype(toEigen(std::declval<Matrix&>())), Eigen::Map<RowMajorMatrixXd>>);
static_assert(std::is_same_v<decltype(toEigen(std::declval<const Matrix&>())), Eigen::Map<const RowMajorMatrixXd>>);

namespace {

// The Eigen map must alias the YARP storage: same pointer, same size, same values.
bool checkConsistency(const Vector& v)
{
    auto e = toEigen(v);
    if (e.data() != v.data() || static_cast<size_t>(e.size()) != v.size()) {
        return false;
    }
    for (size_t i = 0; i < v.size(); i++) {
        if (e(static_cast<Eigen::Index>(i)) != v[i]) {
            return false;
        }
    }
    return true;
}

bool checkConsistency(const Matrix& m)
{
    auto e = toEigen(m);
    if (e.data() != m.data() ||
        static_cast<size_t>(e.rows()) != m.rows() ||
        static_cast<size_t>(e.cols()) != m.cols()) {
        return false;
    }
    for (size_t r = 0; r < m.rows(); r++) {
        for (size_t c = 0; c < m.cols(); c++) {
            if (e(static_cast<Eigen::Index>(r), static_cast<Eigen::Index>(c)) != m(r, c)) {
                return false;
            }
        }
    }
    return true;
}

Matrix makeTestMatrix(size_t rows, size_t cols)
{
    Matrix m(rows, cols);
    for (size_t r = 0; r < rows; r++) {
        for (size_t c = 0; c < cols; c++) {
            m(r, c) = static_cast<double>(r * cols + c);
        }
    }
    return m;
}

} // namespace

TEST_CASE("eigen::EigenTest", "[yarp::eigen]")
{
    SECTION("Vector map is consistent")
    {
        Vector a{1.0, 2.0, 3.0, 4.0, 5.0};
        CHECK(checkConsistency(a)); // after creation

        Vector b;
        b = a;
        CHECK(checkConsistency(b)); // after copy
        CHECK(toEigen(b).data() != toEigen(a).data()); // copy owns its own storage

        b.resize(100);
        CHECK(checkConsistency(b)); // after resize

        for (int k = 0; k < 100; k++) {
            a.push_back(1.0);
        }
        CHECK(checkConsistency(a)); // after push_back

        Vector c = a;
        CHECK(checkConsistency(c)); // after copy construction
    }

    SECTION("Empty Vector")
    {
        Vector v;
        auto e = toEigen(v);
        CHECK(e.size() == 0);

        const Vector& cv = v;
        CHECK(toEigen(cv).size() == 0);
    }

    SECTION("Writing through the Vector map modifies the YARP Vector")
    {
        Vector v(4, 0.0);
        toEigen(v) = Eigen::Vector4d(1.0, 2.0, 3.0, 4.0);
        CHECK(v[0] == 1.0);
        CHECK(v[1] == 2.0);
        CHECK(v[2] == 3.0);
        CHECK(v[3] == 4.0);

        toEigen(v) *= 2.0;
        CHECK(v[3] == 8.0);

        v[0] = -1.0; // and the other way round
        CHECK(toEigen(v)(0) == -1.0);
    }

    SECTION("Matrix map is consistent")
    {
        Matrix a = makeTestMatrix(5, 5);
        CHECK(checkConsistency(a)); // after creation

        Matrix b;
        b = a;
        CHECK(checkConsistency(b)); // after copy
        CHECK(toEigen(b).data() != toEigen(a).data()); // copy owns its own storage

        b.resize(100, 100);
        CHECK(checkConsistency(b)); // after resize

        Matrix s = a.submatrix(1, 2, 1, 3);
        REQUIRE(s.rows() == 2);
        REQUIRE(s.cols() == 3);
        CHECK(checkConsistency(s)); // submatrix
        CHECK(toEigen(s) == toEigen(a).block(1, 1, 2, 3));

        Matrix c = a;
        CHECK(checkConsistency(c)); // after copy construction
    }

    SECTION("Matrix map is row-major")
    {
        // Non-square on purpose: a rows/cols swap or a column-major map would show up here.
        Matrix m = makeTestMatrix(2, 3);
        auto e = toEigen(m);
        REQUIRE(e.rows() == 2);
        REQUIRE(e.cols() == 3);
        CHECK(e.outerStride() == 3);
        CHECK(e(0, 2) == 2.0);
        CHECK(e(1, 0) == 3.0);
        CHECK(&e(1, 0) == m.data() + 3);
    }

    SECTION("Empty Matrix")
    {
        Matrix m;
        auto e = toEigen(m);
        CHECK(e.rows() == 0);
        CHECK(e.cols() == 0);
        CHECK(e.size() == 0);
    }

    SECTION("Writing through the Matrix map modifies the YARP Matrix")
    {
        Matrix m(2, 2);
        toEigen(m) = RowMajorMatrixXd::Identity(2, 2);
        CHECK(m(0, 0) == 1.0);
        CHECK(m(0, 1) == 0.0);
        CHECK(m(1, 0) == 0.0);
        CHECK(m(1, 1) == 1.0);

        toEigen(m).row(1) << 5.0, 6.0;
        CHECK(m(1, 0) == 5.0);
        CHECK(m(1, 1) == 6.0);

        m(0, 1) = 7.0; // and the other way round
        CHECK(toEigen(m)(0, 1) == 7.0);
    }

    SECTION("Eigen expressions on YARP data")
    {
        const Matrix a = makeTestMatrix(2, 3);
        const Matrix b = makeTestMatrix(3, 2);
        const Vector v{1.0, 2.0, 3.0};

        Matrix ab(2, 2);
        toEigen(ab) = toEigen(a) * toEigen(b);
        // a = [0 1 2; 3 4 5], b = [0 1; 2 3; 4 5]
        CHECK(ab(0, 0) == 10.0);
        CHECK(ab(0, 1) == 13.0);
        CHECK(ab(1, 0) == 28.0);
        CHECK(ab(1, 1) == 40.0);

        Vector av(2);
        toEigen(av) = toEigen(a) * toEigen(v);
        CHECK(av[0] == 8.0);
        CHECK(av[1] == 26.0);

        Matrix at(3, 2);
        toEigen(at) = toEigen(a).transpose();
        for (size_t r = 0; r < 3; r++) {
            for (size_t c = 0; c < 2; c++) {
                CHECK(at(r, c) == a(c, r));
            }
        }
    }
}
