import * as path from 'path';
import * as fs from 'fs';
import { Connection } from 'vscode-languageserver/node';

export function findLSPDriverBinary(): string | null
{
    if (process.env.TESSELATE_LSP)
    {
        return process.env.TESSELATE_LSP;
    }
    const possiblePaths =
    [
        path.join(__dirname, '../../../build/release/tesselate-lsp'),
        path.join(process.cwd(), 'build/release/tesselate-lsp')
    ];
    for (const p of possiblePaths)
    {
        if (fs.existsSync(p)) return p;
    }
    return null;
}

export class Logger
{
    constructor(private connection: Connection) {}

    log(message: string)
    {
        this.connection.console.log(`[Tesselate] ${message}`);
    }

    error(message: string)
    {
        this.connection.console.error(`[Tesselate error] ${message}`);
    }

    warn(message: string)
    {
        this.connection.console.warn(`[Tesselate warning] ${message}`);
    }
}
