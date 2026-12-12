// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include <mutex>

enum Mode { idle };

struct Implicit {
    Implicit(int) {}
};

struct Base {
    virtual void operate() = 0;
};

struct ThrowingCleanup {
    static constexpr bool kNonthrowing = false;

    ~ThrowingCleanup() noexcept(kNonthrowing) {}
};

void discarded_guard(std::mutex& mutex, int& value) {
    std::lock_guard{mutex};
    ++value;
}

int* mutable_address(const int& value) {
    return const_cast<int*>(&value);
}

struct Derived : Base {
    void operate() override {}
};

Derived& unchecked_downcast(Base& value) {
    return static_cast<Derived&>(value);
}

union Overlay {
    int integer;
    float floating;
};

float read_overlay(Overlay& value) {
    return value.floating;
}
