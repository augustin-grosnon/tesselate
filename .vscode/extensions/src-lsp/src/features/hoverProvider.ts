import { Hover, HoverParams } from 'vscode-languageserver/node';
import { TextDocument } from 'vscode-languageserver-textdocument';
import { SemanticAnalyzer } from '../semantic/semanticAnalyzer';
import { Logger } from '../utils';

export class HoverProvider
{
    constructor(private semanticAnalyzer: SemanticAnalyzer, private logger?: Logger) {}

    provideHover(params: HoverParams, document: TextDocument): Hover | null
    {
        const line = params.position.line;
        const character = params.position.character;
        const text = document.getText();
        const lines = text.split('\n');

        if (line >= lines.length)
        {
            this.logger?.log(`[HoverProvider] Line out of bounds: line=${line}, total=${lines.length}`);
            return null;
        }

        const lineText = lines[line];
        const word = this.getWordAtPosition(lineText, character);
        this.logger?.log(`[HoverProvider] Resolve hover at L${line + 1}:${character + 1}, word='${word || '<none>'}'`);

        if (!word)
        {
            this.logger?.log('[HoverProvider] No word at cursor position');
            return null;
        }

        const methodInfo = this.resolveMethodHover(lineText, character, line + 1);
        if (methodInfo)
        {
            this.logger?.log(`[HoverProvider] Method hover resolved: ${methodInfo.name}`);
            return this.createFunctionHover(methodInfo, 'method');
        }

        const symbolInfo = this.semanticAnalyzer.getSymbol(word, line + 1) || this.resolveSymbolFallback(word, line + 1);
        if (symbolInfo)
        {
            this.logger?.log(`[HoverProvider] Symbol hover resolved: ${symbolInfo.name} (${symbolInfo.kind})`);
            return this.createSymbolHover(symbolInfo);
        }

        const classInfo = this.semanticAnalyzer.getClass(word);
        if (classInfo)
        {
            this.logger?.log(`[HoverProvider] Class hover resolved: ${classInfo.name}`);
            return this.createClassHover(classInfo);
        }

        const funcInfo = this.semanticAnalyzer.getFunction(word);
        if (funcInfo)
        {
            this.logger?.log(`[HoverProvider] Function hover resolved: ${funcInfo.name}`);
            return this.createFunctionHover(funcInfo, 'function');
        }

        const fallbackMethod = this.findAnyMethodByName(word);
        if (fallbackMethod)
        {
            this.logger?.log(`[HoverProvider] Method fallback hover resolved: ${fallbackMethod.name}`);
            return this.createFunctionHover(fallbackMethod, 'method');
        }

        this.logger?.log(`[HoverProvider] No hover match for '${word}' at line ${line + 1}`);

        return null;
    }

    private getWordAtPosition(line: string, character: number): string | null
    {
        if (!line.length) return null;

        let index = Math.min(Math.max(character, 0), line.length - 1);
        if (!this.isWordChar(line[index]) && index > 0 && this.isWordChar(line[index - 1]))
        {
            index -= 1;
        }

        if (!this.isWordChar(line[index])) return null;

        let start = index;
        while (start > 0 && this.isWordChar(line[start - 1]))
        {
            start--;
        }

        let end = index;
        while (end + 1 < line.length && this.isWordChar(line[end + 1]))
        {
            end++;
        }

        const word = line.substring(start, end + 1);
        return /^[a-zA-Z_][a-zA-Z0-9_]*$/.test(word) ? word : null;
    }

    private isWordChar(char: string): boolean
    {
        return /[a-zA-Z0-9_]/.test(char);
    }

    private createSymbolHover(symbolInfo: any): Hover
    {
        let hoverText = '';
        switch (symbolInfo.kind)
        {
            case 'variable':
                hoverText = `(variable) ${symbolInfo.name}: ${symbolInfo.type}`;
                if (symbolInfo.isArray && symbolInfo.dimensions)
                {
                    hoverText += `[${symbolInfo.dimensions.join('][')}]`;
                }
                break;
            case 'parameter':
                hoverText = `(parameter) ${symbolInfo.name}: ${symbolInfo.type}`;
                if (symbolInfo.isArray && symbolInfo.dimensions)
                {
                    hoverText += `[${symbolInfo.dimensions.join('][')}]`;
                }
                break;
            case 'function':
                hoverText = `(function) ${symbolInfo.name}(): ${symbolInfo.returnType || symbolInfo.type}`;
                break;
            case 'method':
                hoverText = `(method) ${symbolInfo.name}(): ${symbolInfo.returnType || symbolInfo.type}`;
                break;
            case 'property':
                hoverText = `(property) ${symbolInfo.name}: ${symbolInfo.type}`;
                break;
            case 'class':
                hoverText = `(class) ${symbolInfo.name}`;
                break;
        }

        if (symbolInfo.scope && symbolInfo.scope.name)
        {
            hoverText += `\n\nScope: ${symbolInfo.scope.name}`;
        }

        if (symbolInfo.references && symbolInfo.references.length > 0)
        {
            hoverText += `\n${symbolInfo.references.length} reference(s)`;
        }

        return {
            contents:
            {
                kind: 'markdown',
                value: `\`\`\`src\n${hoverText}\n\`\`\``
            }
        };
    }

    private createClassHover(classInfo: any): Hover
    {
        let hoverText = `class ${classInfo.name}`;

        if (classInfo.inherits && classInfo.inherits.length > 0)
        {
            hoverText += ` inherits ${classInfo.inherits.join(', ')}`;
        }

        hoverText += `\nReferences: ${classInfo.referenceCount || 0}`;

        hoverText += '\n\n**Members:**\n';
        for (const [name, member] of classInfo.members)
        {
            hoverText += `- ${name}: ${member.type}\n`;
        }

        hoverText += '\n**Methods:**\n';
        for (const [name, method] of classInfo.methods)
        {
            const params = method.parameters.map((p: any) => `${p.name}: ${p.type}`).join(', ');
            hoverText += `- ${name}(${params}): ${method.returnType} [refs: ${method.referenceCount || 0}]\n`;
        }

        return {
            contents:
            {
                kind: 'markdown',
                value: hoverText
            }
        };
    }

    private createFunctionHover(funcInfo: any, kind: 'function' | 'method'): Hover
    {
        const params = funcInfo.parameters.map((p: any) =>
        {
            let paramStr = `${p.name}: ${p.type}`;
            if (p.dimensions && p.dimensions.length > 0)
            {
                paramStr += p.dimensions.map((d: number) => `[${d || ''}]`).join('');
            }
            return paramStr;
        }).join(', ');

        const hoverText = `(${kind}) ${funcInfo.name}(${params}): ${funcInfo.returnType}\nReferences: ${funcInfo.referenceCount || 0}`;

        return {
            contents:
            {
                kind: 'markdown',
                value: `\`\`\`src\n${hoverText}\n\`\`\``
            }
        };
    }

    private resolveMethodHover(lineText: string, character: number, line: number)
    {
        const dotPattern = /([a-zA-Z_][a-zA-Z0-9_]*)\s*\.\s*([a-zA-Z_][a-zA-Z0-9_]*)/g;
        let match: RegExpExecArray | null;

        while ((match = dotPattern.exec(lineText)) !== null)
        {
            const receiver = match[1];
            const methodName = match[2];
            const methodStart = match.index + match[0].lastIndexOf(methodName);
            const methodEnd = methodStart + methodName.length;

            if (character < methodStart || character > methodEnd)
            {
                continue;
            }

            const receiverSymbol = this.semanticAnalyzer.getSymbol(receiver, line);
            const receiverType = receiverSymbol?.type;
            if (!receiverType)
            {
                continue;
            }

            const classInfo = this.semanticAnalyzer.getClass(receiverType);
            const classMethod = classInfo?.methods.get(methodName) || classInfo?.methods.get(`${receiverType}::${methodName}`);
            if (classMethod)
            {
                return classMethod;
            }

            const definedMethod = this.semanticAnalyzer.getFunction(`${receiverType}::${methodName}`);
            if (definedMethod)
            {
                return definedMethod;
            }
        }

        return null;
    }

    private findAnyMethodByName(methodName: string)
    {
        for (const funcInfo of this.semanticAnalyzer.getAllFunctions().values())
        {
            if (funcInfo.name === methodName || funcInfo.name.endsWith(`::${methodName}`))
            {
                return funcInfo;
            }
        }
        return null;
    }

    private resolveSymbolFallback(name: string, line: number)
    {
        const allSymbols = this.semanticAnalyzer.getAllSymbols().filter(s => s.name === name);
        if (allSymbols.length === 0)
        {
            return null;
        }

        let best = allSymbols[0];
        for (const symbol of allSymbols)
        {
            if (symbol.line <= line && symbol.line >= best.line)
            {
                best = symbol;
            }
        }

        this.logger?.log(`[HoverProvider] Fallback symbol match: ${best.name} (${best.kind}) declared at L${best.line}`);
        return best;
    }
}
