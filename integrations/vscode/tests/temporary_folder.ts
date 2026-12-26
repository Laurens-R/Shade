import { mkdirSync, mkdtempSync, realpathSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import * as path from 'node:path';
import type { TestContext } from 'node:test';

/// A folder with files that exists until the test ends.
export class temporary_folder {
    //the real path, because the temporary folder of macOS is a symbolic link
    public readonly path = realpathSync(mkdtempSync(path.join(tmpdir(), 'shade-test-')));

    public constructor(test: TestContext) {
        test.after(() => rmSync(this.path, { recursive: true }));
    }

    /// Returns the path of the file.
    public add(name: string, text = '', mode = 0o644): string {
        const file = path.join(this.path, name);
        mkdirSync(path.dirname(file), { recursive: true });
        writeFileSync(file, text, { mode });

        return file;
    }
}
