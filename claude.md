# Overal Agent Instructions

## About this file

The rules in this file ARE REQUIRED.

## Project Description

This project contains a compiler and runtime for the Shade programming language. The project is under progress so certain subsystems either do not exist or are in progress.

## Relevant documentation

While working on this project, refer to /docs/ for all relevant information about the project, the language and the compiler and runtime design. The design documents and language documentation are always the source of truth never the other way around. If any changes are made  from a code perspective to the compiler, always verify if it matches the language- and compiler design. If the design documentation is inconclusive or lacks the required design documents and/or language specification, always flag it with the user and don't continue until the specification has been written.

Under /docs/ideas you will find ideas which can be worked upon. These are not part of the official documentation, but purely ideas to be worked on later. Do not take the documents under /docs/ideas as a truth.

## Way of working
- ALWAYS refer to /docs/ before making a change OR making a design decision. Always check if the existing docs have something to say about the thing you are creating/changing. The documentation is ALWAYS LEADING. If documentation does not exist; flag it and don't proceed with build until the user says the specification is complete.
- If a certain architecture piece is not described in the design docs, flag it with the user and ALWAYS ask on how to proceed.
- If the specification has been completed by the user, but you still encounter open areas, or you need to make assumptions because certains aspects are not verified: do NOT continue, ask questions about the open points to the user and don't proceed until they are answered.
- always use the /agent folder for storing memory related matters that pertain to this project. Never use global system memory for the agent. Also use this /agent subfolder to track progress, open questions, closed questions with their awnsers, etc.
- only load certain pieces of documentation, agent files, memory, etc into context when they are actually needed. Never load in everything and be very specific about it.
- under /docs/project you can find all information related to ways of working, coding standards etc. Always follow the rules in these files. The facts in this folder is always required in every session.
- before starting to work on a design for something ALWAYS verify if a design doesn't already exist. Use the existing design always as a starting point.
- "First make it work, then optimize" does not mean that the first version can be naive. If a smart solution or best practice is obvious, use it from the start.

## building & testing

- use a maximum of 6 build threads when using CMake
- make use of incremental builds to speed up the development process.
- only perform one build at a time
- note that this project is being developed using CLion
- make sure changes and functionality are always tested through unit tests.
- run specific unit tests while developing and only the full suite when the build of a feature is completed.
- if a change is only written in Shade (`.shade` files, such as those in `lib/std/shade`), do not run the full suite. Only run the unit tests in Shade: `shade --test lib/std/shade/tests`, with and without `--debug`.
- in general: never change unit tests to make it pass. Always make sure a test reflects the design/language spec and fix the actual code of the corresponding subsystems instead.
- Make changes as small as possible within the change that is actually needed.
- Always try to verify code using unit tests. If unit tests are not present yet for certain verifications; create them. Then make the required changes and rerun the tests and verify.
- Never test or verify using custom scripts. Always use the facilities available in the project.