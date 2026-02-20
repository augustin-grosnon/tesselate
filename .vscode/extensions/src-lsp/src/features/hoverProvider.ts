import { Hover, HoverParams } from 'vscode-languageserver/node';
import { TextDocument } from 'vscode-languageserver-textdocument';
import { SemanticAnalyzer } from '../semantic/semanticAnalyzer';

export class HoverProvider
{
    constructor(private semanticAnalyzer: SemanticAnalyzer) {}

    provideHover(params: HoverParams, document: TextDocument): Hover | null
    {
        const line = params.position.line;
        const character = params.position.character;
        const text = document.getText();
        const lines = text.split('\n');

        if (line >= lines.length) return null;

        const lineText = lines[line];
        const word = this.getWordAtPosition(lineText, character);

        if (!word) return null;

        const symbolInfo = this.semanticAnalyzer.getSymbol(word, line + 1);
        if (symbolInfo)
        {
            return this.createSymbolHover(symbolInfo);
        }

        const classInfo = this.semanticAnalyzer.getClass(word);
        if (classInfo)
        {
            return this.createClassHover(classInfo);
        }

        const funcInfo = this.semanticAnalyzer.getFunction(word);
        if (funcInfo)
        {
            return this.createFunctionHover(funcInfo);
        }

        return null;
    }

    private getWordAtPosition(line: string, character: number): string | null
    {
        const wordMatch = line.substring(0, character + 1).match(/[a-zA-Z_][a-zA-Z0-9_]*$/);
        return wordMatch ? wordMatch[0] : null;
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

        hoverText += '\n\n**Members:**\n';
        for (const [name, member] of classInfo.members)
        {
            hoverText += `- ${name}: ${member.type}\n`;
        }

        hoverText += '\n**Methods:**\n';
        for (const [name, method] of classInfo.methods)
        {
            const params = method.parameters.map((p: any) => `${p.name}: ${p.type}`).join(', ');
            hoverText += `- ${name}(${params}): ${method.returnType}\n`;
        }

        return {
            contents:
            {
                kind: 'markdown',
                value: hoverText
            }
        };
    }

    private createFunctionHover(funcInfo: any): Hover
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

        const hoverText = `(function) ${funcInfo.name}(${params}): ${funcInfo.returnType}`;

        return {
            contents:
            {
                kind: 'markdown',
                value: `\`\`\`src\n${hoverText}\n\`\`\``
            }
        };
    }
}
