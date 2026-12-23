# Open questions: language specification

Raised on 2026-12-19, while writing the first draft of `/docs/language`.

The specification contains no status markers: whatever it states is defined. Undecided points are only listed here, never in `/docs/language`.

When a question is answered: update the chapter in `/docs/language`, and move the question with its answer to the file of its subject, see [Closed](#closed). Numbers are never reused.

The proposals are suggestions from the agent, not decisions.

The user deferred Q96 on 2026-12-19; do not raise it again until the user does.

| # | Question | Proposal |
|---|---|---|
| Q96 | Which part of the compiler handles `import`: a step before the parser, that puts the tokens of all files together, or pass 1 of the parser? `/docs/compiler` does not describe it. | A step before the parser. The specification says that the content replaces the import, so the parser then never sees one. |
| Q341 | How does a declaration mark variable arguments of a C function, and which values can be passed? Follows from Q340. C itself converts these arguments: `f32` to `f64`, and integers smaller than 32 bits and `bool` to 32 bits. That is an exception to the rule that nothing is converted. | `...` as the last parameter, as in `ref func printf(string format, ...) -> i32;`, only with `@external_c`, and after at least one other parameter. Every type that can be a parameter for C is allowed. The conversions of C are applied. |

## Closed

The answers are divided by subject. Only open the file that you need, or search for the number in `agent/closed-questions`.

| File | Subject | Questions |
|---|---|---|
| [closed-questions/lexical.md](closed-questions/lexical.md) | Lexical structure | Q39, Q1, Q2, Q3, Q4, Q5, Q6, Q7, Q8, Q9, Q10, Q64b, Q64c, Q64j, Q92, Q93, Q94, Q95 |
| [closed-questions/types.md](closed-questions/types.md) | Types, strings and conversions | Q11, Q14, Q16, Q17, Q18, Q55, Q56, Q57, Q64h, Q12, Q101, Q105, Q126, Q138, Q146, Q147, Q153, Q154, Q171, Q203, Q314 |
| [closed-questions/references-and-arrays.md](closed-questions/references-and-arrays.md) | Arrays, null, references and moving | Q13, Q15, Q58, Q60, Q87, Q88, Q89, Q100, Q123, Q124, Q128, Q140, Q141, Q142, Q150, Q152, Q155, Q167, Q168, Q169, Q170, Q183, Q189, Q190, Q197, Q204, Q104, Q106, Q255, Q256, Q257, Q258, Q259, Q260, Q261, Q262, Q263, Q265, Q266, Q267, Q268, Q269, Q270, Q271, Q272, Q273, Q274, Q275, Q276, Q277, Q278, Q279, Q280, Q281, Q282, Q283, Q284, Q285, Q286, Q287, Q288, Q289, Q290, Q302, Q305, Q310, Q312, Q317, Q318 |
| [closed-questions/modules.md](closed-questions/modules.md) | Modules, imports and program start | Q23, Q19, Q20, Q21, Q22, Q137, Q148, Q149, Q164, Q166, Q251, Q307 |
| [closed-questions/structs.md](closed-questions/structs.md) | Structs and members | Q24, Q25, Q26, Q27, Q66, Q102, Q110, Q113, Q118, Q145, Q158, Q159, Q160, Q174, Q176, Q177, Q182, Q306, Q308, Q315, Q319, Q320, Q321 |
| [closed-questions/functions.md](closed-questions/functions.md) | Functions, overloading, lambdas, external functions and attributes | Q29, Q28, Q30, Q31, Q32, Q33, Q53, Q62, Q64g, Q65, Q109, Q134, Q136, Q144, Q151, Q165, Q178, Q179, Q181, Q184, Q201, Q214, Q215, Q216, Q217, Q218, Q219, Q220, Q221, Q222, Q223, Q224, Q225, Q226, Q227, Q228, Q233, Q234, Q235, Q236, Q241, Q242, Q245, Q246, Q247, Q252, Q291, Q300, Q322 |
| [closed-questions/variables-and-statements.md](closed-questions/variables-and-statements.md) | Variables and statements | Q36, Q34, Q35, Q45, Q46, Q47, Q48, Q61, Q49, Q50, Q54, Q64d, Q64e, Q64f, Q64i, Q115, Q143, Q163, Q185, Q186, Q187, Q188, Q205, Q206, Q249, Q316 |
| [closed-questions/expressions.md](closed-questions/expressions.md) | Expressions and operators | Q38, Q37, Q40, Q41, Q42, Q43, Q44, Q63, Q64a, Q64, Q114, Q125, Q127, Q129, Q139, Q191, Q192, Q193, Q194, Q195, Q196, Q198, Q199, Q202, Q309, Q342, Q344 |
| [closed-questions/generics.md](closed-questions/generics.md) | Generics | Q51, Q52, Q67, Q68, Q69, Q82, Q70, Q71, Q72, Q73, Q83, Q74, Q75, Q76, Q77, Q78, Q79, Q80, Q81, Q84, Q85, Q86, Q117, Q135, Q200, Q238, Q239, Q244, Q248, Q253, Q254, Q264 |
| [closed-questions/compiler.md](closed-questions/compiler.md) | Compiler design | Q90, Q91, Q98, Q99, Q97, Q107, Q108, Q111, Q112, Q103, Q116, Q119, Q120, Q121, Q122, Q130, Q131, Q132, Q133, Q156, Q157, Q161, Q162, Q172, Q173, Q175, Q180, Q207, Q208, Q209, Q210, Q211, Q212, Q213, Q229, Q230, Q231, Q232, Q237, Q240, Q243, Q250, Q292, Q293, Q294, Q295, Q296, Q297, Q298, Q299, Q301, Q303, Q304, Q311, Q313, Q323, Q324, Q325, Q326, Q327, Q328, Q329, Q330, Q331, Q332, Q333, Q334, Q335, Q336, Q337, Q338, Q339, Q340, Q343, Q346, Q345, Q347 |
