import * as path from 'node:path';

import * as vscode from 'vscode';
import { LanguageClient } from 'vscode-languageclient/node';

import { get_program_name } from './toolset_finder.ts';

/// The language server of this window. See /docs/integrations/vscode.md#starting-and-stopping-the-server.
export class server_connection implements vscode.Disposable {
    private readonly p_log: vscode.LogOutputChannel;
    /// The client does not remove it, so every client uses the same one.
    private readonly p_file_changes = vscode.workspace.createFileSystemWatcher('**/*.shade');
    private p_client: LanguageClient | undefined;
    /// The last start or stop. Each one waits for the one before it, so that there are never two servers.
    private p_last_step: Promise<void> = Promise.resolve();

    public constructor(log: vscode.LogOutputChannel) {
        this.p_log = log;
    }

    /// Stops the server that runs now, and starts the one in the folder. Without a folder, no server runs.
    public restart(toolset_folder: string | undefined): Promise<void> {
        return this.add_step(async () => {
            await this.stop_client();

            if (toolset_folder !== undefined) {
                this.p_client = this.make_client(toolset_folder);
                await this.p_client.start();
            }
        });
    }

    public stop(): Promise<void> {
        return this.add_step(() => this.stop_client());
    }

    public dispose(): void {
        this.p_file_changes.dispose();
    }

    private add_step(step: () => Promise<void>): Promise<void> {
        const result = this.p_last_step.then(step);
        //a server that does not start must not prevent the next try
        this.p_last_step = result.catch(() => undefined);

        return result;
    }

    private async stop_client(): Promise<void> {
        const client = this.p_client;
        this.p_client = undefined;

        try {
            await client?.dispose();
        } catch (error) {
            //the server had already stopped by itself
            this.p_log.warn(String(error));
        }
    }

    private make_client(toolset_folder: string): LanguageClient {
        return new LanguageClient('shade', 'Shade', { command: path.join(toolset_folder, get_program_name('shade-lsp')) }, {
            documentSelector: [{ scheme: 'file', language: 'shade' }],
            synchronize: { fileEvents: this.p_file_changes },
            outputChannel: this.p_log
        });
    }
}
