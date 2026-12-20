import { spawn } from 'child_process';
import * as fs from 'fs';
import * as os from 'os';
import * as path from 'path';
import { LSPDriverOutput } from './types';
import { Logger, findLSPDriverBinary } from './utils';

export class LSPDriverRunner
{
    constructor(private logger: Logger) {}

    async run(filePath: string, documentPath: string | undefined, includeAdvisoryDiagnostics: boolean): Promise<LSPDriverOutput | null>
    {
        const lspDriverPath = findLSPDriverBinary();
        if (!lspDriverPath)
        {
            this.logger.error('tesselate-lsp not found. Run ./build.sh build at the repository root');
            return null;
        }

        const args = [filePath];
        if (documentPath)
        {
            args.push('--path', documentPath);
        }
        if (!includeAdvisoryDiagnostics)
        {
            args.push('--suppress-advisory-diagnostics');
        }

        this.logger.log(`Running LSP driver: ${lspDriverPath} ${args.join(' ')}`);

        return new Promise((resolve) =>
        {
            const proc = spawn(lspDriverPath, args);
            let stdout = '';
            let stderr = '';

            proc.stdout.on('data', (data) => { stdout += data; });
            proc.stderr.on('data', (data) => { stderr += data; });

            proc.on('close', (code) =>
            {
                this.logger.log(`[LSPDriver] Exited with code: ${code}`);

                if (code !== 0)
                {
                    this.logger.error(`[LSPDriver] Error (code ${code}): ${stderr}`);
                    resolve(null);
                    return;
                }

                if (stderr) this.logger.warn(`[LSPDriver] stderr: ${stderr}`);
                this.logger.log(`[LSPDriver] stdout length: ${stdout.length} bytes`);

                try
                {
                    const result = JSON.parse(stdout);
                    this.logger.log(
                        `[LSPDriver] SUCCESS - Tokens: ${result.tokens?.length || 0}, ` +
                        `Lex errors: ${result.lexingErrors?.length || 0}, ` +
                        `Syntax errors: ${result.syntaxErrors?.length || 0}, ` +
                        `AST: ${result.ast ? 'PRESENT (type: ' + result.ast.type + ')' : 'NULL'}`
                    );
                    this.logger.log(`AST root type raw: ${result.ast?.type ?? 'null'}`);
                    if (result.ast)
                    {
                        this.logger.log(`[LSPDriver] AST root children: ${result.ast.children?.length || 0}`);
                    }
                    resolve(result);
                }
                catch (e)
                {
                    this.logger.error(`[LSPDriver] JSON parse error: ${e}\nOutput: ${stdout.substring(0, 500)}`);
                    resolve(null);
                }
            });

            proc.on('error', (err) =>
            {
                this.logger.error(`Failed to spawn LSP driver: ${err.message}`);
                resolve(null);
            });
        });
    }

    async runOnText(text: string, documentPath: string | undefined, includeAdvisoryDiagnostics: boolean): Promise<LSPDriverOutput | null>
    {
        const tempDirPrefix = path.join(os.tmpdir(), 'lspdriver-');
        const tempDir = fs.mkdtempSync(tempDirPrefix);
        const tmpFile = path.join(tempDir, 'document.tsl');
        this.logger.log(`Writing temp file: ${tmpFile} (chars=${text.length})`);

        try
        {
            fs.writeFileSync(tmpFile, text);
        }
        catch (e)
        {
            this.logger.error(`Failed to write temp file: ${e}`);
            return null;
        }

        const result = await this.run(tmpFile, documentPath, includeAdvisoryDiagnostics);

        try
        {
            fs.rmSync(tempDir, { recursive: true, force: true });
        }
        catch (e)
        {
            this.logger.warn(`Failed to delete temp directory: ${e}`);
        }

        return result;
    }
}
