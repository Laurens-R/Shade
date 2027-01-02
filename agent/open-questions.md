# Open questions: language specification

Raised on 2026-12-19, while writing the first draft of `/docs/language`.

The specification contains no status markers: whatever it states is defined. Undecided points are only listed here, never in `/docs/language`.

When a question is answered: update the chapter in `/docs/language`, and move the question with its answer to the file of its subject, see [Closed](#closed). Numbers are never reused.

The proposals are suggestions from the agent, not decisions.

| Nr | Question | Proposal | Raised |
|---|---|---|---|
| Q563 | Do calculations also move out of a loop with a call? The measurement of Q555 shows no difference. See [Loops](performance.md#without-one-of-the-passes-1). | No, keep it as it is. | 2027-01-02 |
| Q564 | A release build now takes 24% longer because of the optimizer, and the guideline is 15% (Q561). Is the optimizer made faster first? See [Compile time](performance.md#compile-time-1). | Yes, as a next step. First `loop_unroller`, which does pass 2 and 3 for a complete function again. | 2027-01-02 |

The changes to [loops](../docs/compiler/optimizer.md#8-loops) in the optimizer have the answers to Q553 to Q562. The design was written on 2027-01-02. The user approved it on the same day, and it is built since then, see [progress.md](progress.md).

The [tests in Shade](../docs/runtime/testing.md), with the module [`test`](../docs/runtime/standard-library/testing.md), have the answers to Q543 to Q547. The user approved the design on 2027-01-02, and it was built on the same day, see [progress.md](progress.md). They decided that a folder runs every `.shade` file, because `@test` already says what a test is, and that all tests of a file share one `runtime`: a test that ends it is a finding by itself, and a new one for each test is overkill.

The [language](../docs/language/types/simd.md), the [parser](../docs/compiler/parser/simd.md) and the [code generation](../docs/compiler/code-generation/simd.md) for SIMD have the answers to Q510 to Q523. The design was written and approved by the user on 2027-01-01, and is being built.

The modules `std::console`, `std::files`, `std::filesystem` and `std::time` have a design in [Standard library](../docs/runtime/standard-library.md), with the answers to Q494 to Q508. The user approved it on 2027-01-01. All steps of the [order of building](../docs/runtime/standard-library.md#order-of-building) are built, see [progress.md](progress.md). The user makes `std::collection`, purely in Shade: do not change its files. The exceptions are `set.shade` and `dictionary.shade`, with the `key_table.shade` that they share, which the user asked the agent to write on 2027-01-02. The same holds for `double_linked_list.shade`, `heap.shade`, `priority_queue.shade` and `red_black_tree.shade`.

The user wanted the [generic attributes](../docs/compiler/parser/attributes.md) first. They are built since 2026-12-26. The design of [`@macro`](../docs/language/attributes.md#macros) has the answers to Q457 to Q460 and Q462. The user approved it on 2026-12-26, and it is built since the same day, see [progress.md](progress.md).

[Bytecode files](../docs/compiler/code-generation/bytecode-file.md) and [standalone programs](../docs/runtime/standalone-programs.md) have the answers to Q471 to Q476. The user approved the design on 2026-12-26, and it is built since the same day, see [progress.md](progress.md).

The [language server](../docs/integrations/lsp.md) has the answers to Q481 to Q483. The user approved the design on 2026-12-26, and it is built since the same day, together with the [extension for Visual Studio Code](../docs/integrations/vscode.md), which has the answers to Q484 to Q487. See [progress.md](progress.md).

## Closed

The answers are divided by subject. Only open the file that you need, or search for the number in `agent/closed-questions`.

| File | Subject | Questions |
|---|---|---|
| [closed-questions/lexical.md](closed-questions/lexical.md) | Lexical structure | Q39, Q1, Q2, Q3, Q4, Q5, Q6, Q7, Q8, Q9, Q10, Q64b, Q64c, Q64j, Q92, Q93, Q94, Q95 |
| [closed-questions/types.md](closed-questions/types.md) | Types, strings and conversions | Q11, Q14, Q16, Q17, Q18, Q55, Q56, Q57, Q64h, Q12, Q101, Q105, Q126, Q138, Q146, Q147, Q153, Q154, Q171, Q203, Q314, Q364, Q369, Q370, Q418, Q419, Q420, Q421, Q422, Q423, Q424, Q425, Q426, Q427, Q428, Q429, Q430, Q431, Q510, Q516, Q519, Q525, Q526, Q527, Q528, Q529, Q530, Q531, Q532, Q533, Q534, Q535, Q536 |
| [closed-questions/references-and-arrays.md](closed-questions/references-and-arrays.md) | Arrays, null, references and moving | Q13, Q15, Q58, Q60, Q87, Q88, Q89, Q100, Q123, Q124, Q128, Q140, Q141, Q142, Q150, Q152, Q155, Q167, Q168, Q169, Q170, Q183, Q189, Q190, Q197, Q204, Q104, Q106, Q255, Q256, Q257, Q258, Q259, Q260, Q261, Q262, Q263, Q265, Q266, Q267, Q268, Q269, Q270, Q271, Q272, Q273, Q274, Q275, Q276, Q277, Q278, Q279, Q280, Q281, Q282, Q283, Q284, Q285, Q286, Q287, Q288, Q289, Q290, Q302, Q305, Q310, Q312, Q317, Q318, Q404, Q414, Q524 |
| [closed-questions/modules.md](closed-questions/modules.md) | Modules, imports and program start | Q23, Q19, Q20, Q21, Q22, Q137, Q148, Q149, Q164, Q166, Q251, Q307, Q367, Q96, Q438, Q439, Q440, Q441, Q442, Q443, Q444, Q445, Q446, Q447, Q448 |
| [closed-questions/structs.md](closed-questions/structs.md) | Structs and members | Q24, Q25, Q26, Q27, Q66, Q102, Q110, Q113, Q118, Q145, Q158, Q159, Q160, Q174, Q176, Q177, Q182, Q306, Q308, Q315, Q319, Q320, Q321, Q363, Q371, Q372, Q373, Q374, Q375, Q376, Q377, Q378, Q379, Q380, Q381, Q382, Q383, Q384, Q385, Q386, Q387, Q388, Q389, Q390, Q391, Q392, Q393, Q394, Q395, Q396, Q397, Q398, Q399, Q400, Q401, Q402, Q403, Q413, Q416, Q478, Q479, Q480 |
| [closed-questions/functions.md](closed-questions/functions.md) | Functions, overloading, lambdas, external functions and attributes | Q29, Q28, Q30, Q31, Q32, Q33, Q53, Q62, Q64g, Q65, Q109, Q134, Q136, Q144, Q151, Q165, Q178, Q179, Q181, Q184, Q201, Q214, Q215, Q216, Q217, Q218, Q219, Q220, Q221, Q222, Q223, Q224, Q225, Q226, Q227, Q228, Q233, Q234, Q235, Q236, Q241, Q242, Q245, Q246, Q247, Q252, Q291, Q300, Q322, Q341, Q355, Q356, Q357, Q359, Q360, Q361, Q362, Q366, Q432, Q433, Q434, Q435, Q436, Q457, Q458, Q459, Q460, Q463, Q464, Q515, Q517, Q518 |
| [closed-questions/variables-and-statements.md](closed-questions/variables-and-statements.md) | Variables and statements | Q36, Q34, Q35, Q45, Q46, Q47, Q48, Q61, Q49, Q50, Q54, Q64d, Q64e, Q64f, Q64i, Q115, Q143, Q163, Q185, Q186, Q187, Q188, Q205, Q206, Q249, Q316, Q408, Q409, Q410, Q412 |
| [closed-questions/expressions.md](closed-questions/expressions.md) | Expressions and operators | Q38, Q37, Q40, Q41, Q42, Q43, Q44, Q63, Q64a, Q64, Q114, Q125, Q127, Q129, Q139, Q191, Q192, Q193, Q194, Q195, Q196, Q198, Q199, Q202, Q309, Q342, Q344, Q351, Q352, Q353, Q354, Q358, Q512, Q513, Q514 |
| [closed-questions/generics.md](closed-questions/generics.md) | Generics | Q51, Q52, Q67, Q68, Q69, Q82, Q70, Q71, Q72, Q73, Q83, Q74, Q75, Q76, Q77, Q78, Q79, Q80, Q81, Q84, Q85, Q86, Q117, Q135, Q200, Q238, Q239, Q244, Q248, Q253, Q254, Q264 |
| [closed-questions/compiler.md](closed-questions/compiler.md) | Compiler design | Q90, Q91, Q98, Q99, Q97, Q107, Q108, Q111, Q112, Q103, Q116, Q119, Q120, Q121, Q122, Q130, Q131, Q132, Q133, Q156, Q157, Q161, Q162, Q172, Q173, Q175, Q180, Q207, Q208, Q209, Q210, Q211, Q212, Q213, Q229, Q230, Q231, Q232, Q237, Q240, Q243, Q250, Q292, Q293, Q294, Q295, Q296, Q297, Q298, Q299, Q301, Q303, Q304, Q311, Q313, Q323, Q324, Q325, Q326, Q327, Q328, Q329, Q330, Q331, Q332, Q333, Q334, Q335, Q336, Q337, Q338, Q339, Q340, Q343, Q346, Q345, Q347 – Q350, Q365, Q368, Q405, Q406, Q407, Q411, Q415, Q417, Q449, Q450, Q451, Q452, Q453, Q454, Q455, Q456, Q461, Q462, Q465, Q466, Q467, Q468, Q469, Q470, Q471, Q472, Q473, Q474, Q475, Q476, Q477, Q481, Q482, Q483, Q484, Q485, Q486, Q487, Q488, Q489, Q490, Q491, Q492, Q494, Q495, Q496, Q497, Q498, Q499, Q500, Q501, Q502, Q511, Q520, Q521, Q522, Q523, Q537, Q538, Q539, Q540, Q541, Q542, Q543, Q544, Q545, Q546, Q547, Q549, Q550, Q551, Q552, Q553, Q554, Q555, Q556, Q557, Q558, Q559, Q560, Q561, Q562 |
