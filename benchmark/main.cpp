//
// Created by Laurens Ruijtenberg on 13/09/2026.
//

#include <string_view>

#include <compiler/compile_context.hpp>
#include <compiler/lexer/lexer.hpp>
#include <compiler/parser/parser.hpp>

#include <vendor/nanobench/nanobench.hpp>

int main() {
    constexpr int lookup_count = 4096;

    ankerl::nanobench::Bench bench;
    bench.title("shade")
         .unit("lexer and parser")
         //report per lookup, not per loop
         .batch(lookup_count)
         //the first result becomes the 100% baseline
         .relative(true);

    shade::compile_context context;
    constexpr std::string_view source = R"(
        struct a {
            func test(i32 a, i32 b) {
                i32 c = a + b;
            }
        }

        struct b {
            func test(i32 a, i32 b) {
                i32 c = a + b;
            }
        }

        struct c {
            func test(i32 a, i32 b) {
                i32 c = a + b;
            }
        }
    )";

    bench.run("parser - first pass (extra small)", [&] {
        auto lexer = shade::lexer(source, context);
        const auto tokens = lexer.tokenize();

        auto parser = shade::parser(context, tokens);
        parser.first_mapping_pass();
        parser.second_parsing_pass();
    });

    return 0;
}
