import { spawn } from 'child_process';
import * as fs from 'fs';
import * as os from 'os';
import * as path from 'path';
import { LexerOutput } from './types';
import { Logger, findLexerBinary } from './utils';

export class LexerRunner {
    constructor(private logger: Logger) {}

    async run(filePath: string): Promise<LexerOutput | null> {
        const lexerPath = findLexerBinary();
        if (!lexerPath) {
            this.logger.error('LSPDriver binary not found. Run: make');
            return null;
        }

        this.logger.log(`Running lexer: ${lexerPath} ${filePath}`);

        return new Promise((resolve) => {
            const proc = spawn(lexerPath, [filePath]);
            let stdout = '';
            let stderr = '';

            proc.stdout.on('data', (data) => { stdout += data; });
            proc.stderr.on('data', (data) => { stderr += data; });

            proc.on('close', (code) => {
                this.logger.log(`[LEXER] Exited with code: ${code}`);

                if (code !== 0) {
                    this.logger.error(`[LEXER] Error (code ${code}): ${stderr}`);
                    resolve(null);
                    return;
                }

                if (stderr) this.logger.warn(`[LEXER] stderr: ${stderr}`);
                this.logger.log(`[LEXER] stdout length: ${stdout.length} bytes`);

                try {
                    const result = JSON.parse(stdout);
                    this.logger.log(
                        `[LEXER] SUCCESS - Tokens: ${result.tokens?.length || 0}, ` +
                        `Lex errors: ${result.lexingErrors?.length || 0}, ` +
                        `Syntax errors: ${result.syntaxErrors?.length || 0}, ` +
                        `AST: ${result.ast ? 'PRESENT (type: ' + result.ast.type + ')' : 'NULL'}`
                    );
                    if (result.ast) {
                        this.logger.log(`[LEXER] AST root children: ${result.ast.children?.length || 0}`);
                    }
                    resolve(result);
                } catch (e) {
                    this.logger.error(`[LEXER] JSON parse error: ${e}\nOutput: ${stdout.substring(0, 500)}`);
                    resolve(null);
                }
            });

            proc.on('error', (err) => {
                this.logger.error(`Failed to spawn lexer: ${err.message}`);
                resolve(null);
            });
        });
    }

    async runOnText(text: string): Promise<LexerOutput | null> {
        const tmpFile = path.join(os.tmpdir(), `lexer-${Date.now()}.src`);
        this.logger.log(`Writing temp file: ${tmpFile}`);

        try {
            fs.writeFileSync(tmpFile, text);
        } catch (e) {
            this.logger.error(`Failed to write temp file: ${e}`);
            return null;
        }

        const result = await this.run(tmpFile);

        try {
            fs.unlinkSync(tmpFile);
        } catch (e) {
            this.logger.warn(`Failed to delete temp file: ${e}`);
        }

        return result;
    }
}
