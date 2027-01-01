//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include "math_functions.hpp"

#include <cmath>

#include <runtime/runtime.hpp>

namespace shade {
    namespace {
        /// Each function for one type of number. The address of a function of `std` cannot be used, because C++ does not promise that it has one.
        template <typename type>
        void add_functions(runtime &runtime) {
            runtime.add_optional_function<+[](const type x) noexcept { return std::sin(x); }>("std::math::sin");
            runtime.add_optional_function<+[](const type x) noexcept { return std::cos(x); }>("std::math::cos");
            runtime.add_optional_function<+[](const type x) noexcept { return std::tan(x); }>("std::math::tan");
            runtime.add_optional_function<+[](const type x) noexcept { return std::asin(x); }>("std::math::asin");
            runtime.add_optional_function<+[](const type x) noexcept { return std::acos(x); }>("std::math::acos");
            runtime.add_optional_function<+[](const type x) noexcept { return std::atan(x); }>("std::math::atan");
            runtime.add_optional_function<+[](const type y, const type x) noexcept { return std::atan2(y, x); }>("std::math::atan2");
            runtime.add_optional_function<+[](const type x) noexcept { return std::sinh(x); }>("std::math::sinh");
            runtime.add_optional_function<+[](const type x) noexcept { return std::cosh(x); }>("std::math::cosh");
            runtime.add_optional_function<+[](const type x) noexcept { return std::tanh(x); }>("std::math::tanh");
            runtime.add_optional_function<+[](const type x) noexcept { return std::asinh(x); }>("std::math::asinh");
            runtime.add_optional_function<+[](const type x) noexcept { return std::acosh(x); }>("std::math::acosh");
            runtime.add_optional_function<+[](const type x) noexcept { return std::atanh(x); }>("std::math::atanh");
            runtime.add_optional_function<+[](const type x, const type y) noexcept { return std::pow(x, y); }>("std::math::pow_real");
            runtime.add_optional_function<+[](const type x) noexcept { return std::sqrt(x); }>("std::math::sqrt");
            runtime.add_optional_function<+[](const type x) noexcept { return std::cbrt(x); }>("std::math::cbrt");
            runtime.add_optional_function<+[](const type x, const type y) noexcept { return std::hypot(x, y); }>("std::math::hypot");
            runtime.add_optional_function<+[](const type x) noexcept { return std::exp(x); }>("std::math::exp");
            runtime.add_optional_function<+[](const type x) noexcept { return std::exp2(x); }>("std::math::exp2");
            runtime.add_optional_function<+[](const type x) noexcept { return std::log(x); }>("std::math::log");
            runtime.add_optional_function<+[](const type x) noexcept { return std::log2(x); }>("std::math::log2");
            runtime.add_optional_function<+[](const type x) noexcept { return std::log10(x); }>("std::math::log10");
            runtime.add_optional_function<+[](const type x) noexcept { return std::floor(x); }>("std::math::floor");
            runtime.add_optional_function<+[](const type x) noexcept { return std::ceil(x); }>("std::math::ceil");
            runtime.add_optional_function<+[](const type x) noexcept { return std::trunc(x); }>("std::math::trunc");
            runtime.add_optional_function<+[](const type x) noexcept { return std::round(x); }>("std::math::round");
        }
    }

    void math_functions::add(runtime &runtime) {
        add_functions<float>(runtime);
        add_functions<double>(runtime);
    }
} // shade
