import { SemanticTokensBuilder } from 'vscode-languageserver/node';
import { Token } from './types';
import { ASTAnalyzer } from './astAnalyzer';
import { SemanticAnalyzer } from './semantic/semanticAnalyzer';

export const TOKEN_TYPES =
[
    'keyword', 'type', 'class', 'function', 'parameter',
    'variable', 'number', 'operator', 'comment', 'string',
    'regexp', 'property', 'method', 'punctuation'
];

export const TOKEN_MODIFIERS: string[] = [];

export class SemanticTokenProvider
{
    constructor(
        private tokens: Token[],
        private astAnalyzer: ASTAnalyzer,
        private semanticAnalyzer?: SemanticAnalyzer
    ) {}

    buildSemanticTokens(): SemanticTokensBuilder
    {
        const builder = new SemanticTokensBuilder();

        for (let i = 0; i < this.tokens.length; i++)
        {
            const token = this.tokens[i];
            const prevToken = i > 0 ? this.tokens[i - 1] : null;
            const nextToken = i < this.tokens.length - 1 ? this.tokens[i + 1] : null;

            const column = token.column - 1;
            const line = token.line - 1;
            const semanticType = this.getSemanticTokenType(token, prevToken, nextToken);

            if (semanticType !== null)
            {
                if ((token.type === 'blockcmt' || token.type === 'unterminatedblockcomment') && token.lexeme.includes('\n'))
                {
                    const lines = token.lexeme.split('\n');
                    let currentLine = line;
                    let currentColumn = column;

                    for (let lineIdx = 0; lineIdx < lines.length; lineIdx++)
                    {
                        const lineContent = lines[lineIdx];
                        const lineLength = lineContent.length;

                        if (lineLength > 0)
                        {
                            builder.push(currentLine, currentColumn, lineLength, semanticType, 0);
                        }

                        currentLine++;
                        currentColumn = 0;
                    }
                }
                else
                {
                    builder.push(line, column, token.length, semanticType, 0);
                }
            }
        }

        return builder;
    }

    private getSemanticTokenType(
        token: Token,
        prevToken: Token | null,
        nextToken: Token | null
    ): number | null
    {
        if (['invalidchar', 'invalidnum', 'invalidid'].includes(token.type))
        {
            return 10;
        }

        if (['inlinecmt', 'blockcmt', 'unterminatedblockcomment'].includes(token.type))
        {
            return 8;
        }

        if (['intnum', 'floatnum'].includes(token.type))
        {
            return 6;
        }

        if (['if', 'then', 'else', 'while', 'do', 'end', 'return',
             'public', 'private', 'local', 'inherits', 'and', 'or',
             'not', 'read', 'write', 'main'].includes(token.type))
            {
            return 0;
        }

        if (['integer', 'float', 'void'].includes(token.type))
        {
            return 1;
        }

        if (token.type === 'class')
        {
            return 0;
        }

        if (['plus', 'minus', 'mult', 'div', 'eq', 'noteq',
             'lt', 'gt', 'leq', 'geq', 'assign'].includes(token.type))
            {
            return 7;
        }

        if (['semi', 'comma'].includes(token.type))
        {
            return 13;
        }

        if (['dot', 'colon', 'doublecolon', 'openpar', 'closepar', 'openbrace', 'closebrace', 'opensquare', 'closesquare'].includes(token.type))
        {
            return 13;
        }

        if (token.type === 'id')
        {
            return this.getIdentifierType(token, prevToken, nextToken);
        }

        return null;
    }

    private getIdentifierType(
        token: Token,
        prevToken: Token | null,
        nextToken: Token | null
    ): number
    {
        if (prevToken && ['class', 'inherits'].includes(prevToken.type))
        {
            return 2;
        }

        if (nextToken && nextToken.lexeme === '::')
        {
            return 2;
        }

        if (prevToken && prevToken.lexeme === '::')
        {
            return 12;
        }

        const semanticSymbol = this.semanticAnalyzer?.getSymbol(token.lexeme, token.line);
        if (prevToken && prevToken.lexeme === '.')
        {
            if (nextToken && nextToken.lexeme === '(')
            {
                return 12;
            }
            return 11;
        }

        if (nextToken && nextToken.lexeme === '(')
        {
            if (semanticSymbol && semanticSymbol.kind === 'variable')
            {
                return 5;
            }
            return 3;
        }

        if (semanticSymbol)
        {
            switch (semanticSymbol.kind)
            {
                case 'class': return 2;
                case 'function': return 3;
                case 'method': return 12;
                case 'property': return 11;
                case 'parameter': return 4;
                case 'variable': return 5;
            }
        }

        if (this.semanticAnalyzer?.getClass(token.lexeme)) return 2;

        if (this.semanticAnalyzer?.getFunction(token.lexeme)) return 3;
        for (const funcInfo of this.semanticAnalyzer?.getAllFunctions().values() || [])
        {
            if (funcInfo.name.endsWith(`::${token.lexeme}`))
            {
                return 12;
            }
        }

        const symbolInfo = this.astAnalyzer.getSymbolInfo(token.lexeme, token.line);
        if (symbolInfo)
        {
            switch (symbolInfo.kind)
            {
                case 'class': return 2;
                case 'function': return 3;
                case 'method': return 12;
                case 'property': return 11;
                case 'parameter': return 4;
                case 'variable': return 5;
            }
        }

        const classInfo = this.astAnalyzer.getClassInfo(token.lexeme);
        if (classInfo) return 2;

        const funcInfo = this.astAnalyzer.getFunctionSignature(token.lexeme);
        if (funcInfo) return 3;

        return 5;
    }
}
