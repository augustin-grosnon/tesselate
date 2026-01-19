import * as path from 'path';
import { workspace, ExtensionContext, window } from 'vscode';
import {
    LanguageClient,
    LanguageClientOptions,
    ServerOptions,
    TransportKind
} from 'vscode-languageclient/node';

let client: LanguageClient;

export function activate(context: ExtensionContext) {
    const serverModule = context.asAbsolutePath(path.join('out', 'server.js'));

    const outputChannel = window.createOutputChannel('SRC Language Server');

    const serverOptions: ServerOptions = {
        run: { module: serverModule, transport: TransportKind.ipc },
        debug: {
            module: serverModule,
            transport: TransportKind.ipc,
            options: { execArgv: ['--nolazy', '--inspect=6009'] }
        }
    };

    const clientOptions: LanguageClientOptions = {
        documentSelector: [{ scheme: 'file', language: 'src' }],
        synchronize: {
            fileEvents: workspace.createFileSystemWatcher('**/*.src')
        },
        outputChannel
    };

    client = new LanguageClient(
        'srcLanguageServer',
        'SRC Language Server',
        serverOptions,
        clientOptions
    );

    client.start();

    outputChannel.appendLine('SRC Language Server extension activated');
}

export function deactivate(): Thenable<void> | undefined {
    if (!client) {
        return undefined;
    }
    return client.stop();
}
