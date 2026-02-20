import * as path from 'path';
import * as fs from 'fs';
import { Connection } from 'vscode-languageserver/node';

export function findLSPDriverBinary(): string | null
{
    const possiblePaths =
    [
        path.join(__dirname, '../../../../../LSPDriver'),
        path.join(__dirname, '../../../../LSPDriver'),
        path.join(process.cwd(), 'LSPDriver')
    ];
    for (const p of possiblePaths)
    {
        if (fs.existsSync(p)) return p;
    }
    return null;
}

export function escapeJson(str: string): string
{
    return str
        .replace(/\\/g, '\\\\')
        .replace(/"/g, '\\"')
        .replace(/\n/g, '\\n')
        .replace(/\r/g, '\\r')
        .replace(/\t/g, '\\t');
}

export class Logger
{
    constructor(private connection: Connection) {}

    log(message: string)
    {
        this.connection.console.log(`[SRC LSP] ${message}`);
    }

    error(message: string)
    {
        this.connection.console.error(`[SRC LSP ERROR] ${message}`);
    }

    warn(message: string)
    {
        this.connection.console.warn(`[SRC LSP WARN] ${message}`);
    }
}
