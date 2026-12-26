import { spawnSync } from 'node:child_process';
import { mkdirSync, mkdtempSync, realpathSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import * as path from 'node:path';

/// Runs `editor_tests.ts` inside an editor that has a profile of its own, so the settings and extensions of the user are not used and do not change.
const editor = process.env['SHADE_TEST_EDITOR'];
const toolset_folder = process.env['SHADE_TEST_TOOLSET'];

if (editor === undefined || toolset_folder === undefined) {
    console.error('Set SHADE_TEST_EDITOR to the program of the editor, and SHADE_TEST_TOOLSET to the folder with shade and shade-lsp.');
    process.exit(2);
}

const extension_folder = path.resolve(import.meta.dirname, '../..');
//a short path, because the editor makes a socket in it
const folder = realpathSync(mkdtempSync(path.join(process.platform === 'win32' ? tmpdir() : '/tmp', 'shade-')));

try {
    const project = path.join(folder, 'project');
    mkdirSync(path.join(folder, 'user/User'), { recursive: true });
    mkdirSync(project);
    writeFileSync(path.join(folder, 'user/User/settings.json'), JSON.stringify({ 'shade.toolsetFolder': path.resolve(toolset_folder), 'telemetry.telemetryLevel': 'off', 'update.mode': 'none' }));
    writeFileSync(path.join(project, 'shapes.shade'), 'func get_size(i32 a) -> i32 { return a; }\n');
    writeFileSync(path.join(project, 'main.shade'), 'import "shapes.shade";\n\nexit get_size(3);\n');

    const result = spawnSync(editor, [
        `--extensionDevelopmentPath=${extension_folder}`,
        `--extensionTestsPath=${path.join(extension_folder, 'out/editor_tests.js')}`,
        `--user-data-dir=${path.join(folder, 'user')}`,
        `--extensions-dir=${path.join(folder, 'extensions')}`,
        '--disable-workspace-trust',
        '--skip-welcome',
        '--skip-release-notes',
        project
    ], { stdio: 'inherit', timeout: 60_000 });

    process.exitCode = result.status ?? 1;
} finally {
    rmSync(folder, { recursive: true, force: true });
}
