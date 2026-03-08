import { ASTNode, ASTNodeType } from './types';

const TYPE_NODE_TYPES = new Set<ASTNodeType>([
    ASTNodeType.IntType, ASTNodeType.FloatType, ASTNodeType.VoidType,
    ASTNodeType.ClassType, ASTNodeType.Type,
]);

export function isTypeNode(node: ASTNode): boolean
{
    return TYPE_NODE_TYPES.has(node.type);
}

export function isValueTypeNode(node: ASTNode): boolean
{
    return isTypeNode(node) && node.type !== ASTNodeType.VoidType;
}

export function findChildData(node: ASTNode, type: ASTNodeType): string | null
{
    return node.children?.find(c => c.type === type)?.data ?? null;
}

export function childrenOfType(node: ASTNode, ...types: ASTNodeType[]): ASTNode[]
{
    const set = new Set(types);
    return node.children?.filter(c => set.has(c.type)) ?? [];
}

export function extractTypeName(typeNode: ASTNode): string
{
    switch (typeNode.type)
    {
        case ASTNodeType.IntType:   return 'integer';
        case ASTNodeType.FloatType: return 'float';
        case ASTNodeType.VoidType:  return 'void';
        case ASTNodeType.ClassType:
        {
            const id = typeNode.children?.find(c => c.type === ASTNodeType.Id);
            return id?.data ?? typeNode.data ?? 'unknown';
        }
        default:
            return typeNode.data ?? 'unknown';
    }
}

export function extractDimensions(dimListNode: ASTNode | undefined): number[]
{
    return dimListNode?.children
        ?.filter(c => c.type === ASTNodeType.Dim && c.data != null)
        .map(c => parseInt(c.data!, 10) || 0) ?? [];
}

export function extractInheritance(node: ASTNode): string[]
{
    const list = node.children?.find(c => c.type === ASTNodeType.InheritList);
    return list?.children
        ?.filter(c => c.type === ASTNodeType.Id && c.data != null)
        .map(c => c.data as string) ?? [];
}

export function resolvePosition(
    node: ASTNode | undefined,
    fallback?: ASTNode
): { line: number; column: number }
{
    return findFirstPosition(node) ?? findFirstPosition(fallback) ?? { line: 1, column: 1 };
}

function findFirstPosition(node: ASTNode | undefined): { line: number; column: number } | null
{
    if (!node) return null;
    if (node.line != null && node.line > 0)
    {
        return { line: node.line, column: node.column != null && node.column > 0 ? node.column : 1 };
    }
    for (const child of node.children ?? [])
    {
        const pos = findFirstPosition(child);
        if (pos) return pos;
    }
    return null;
}
