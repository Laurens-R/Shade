//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_HOST_CALL_GUARD_HPP
#define SHADE_HOST_CALL_GUARD_HPP

#include <exception>
#include <string>

namespace shade {
    class runtime;

    /// Makes sure that no exception of the host reaches generated code. See /docs/runtime/external-functions.md#errors-through-host-functions.
    class host_call_guard {
        private:
            /// Without a text, it is a general one.
            static void fail(runtime &owner);
            static bool has_ended(const runtime &owner);

        public:
            /// Ends the program with a runtime error at the place of the call, unless it has ended already.
            static void fail(runtime &owner, const std::string &text);

            /// Calls the function, and returns whether the program must end.
            static bool run(runtime &owner, const auto &function) {
                try {
                    function();
                } catch (const std::exception &exception) {
                    fail(owner, exception.what());
                } catch (...) {
                    fail(owner);
                }

                return has_ended(owner);
            }
    };
} // shade

#endif //SHADE_HOST_CALL_GUARD_HPP
