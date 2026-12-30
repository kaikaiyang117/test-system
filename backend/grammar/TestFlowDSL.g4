grammar TestFlowDSL;

// ============================================================================
// TestFlowDSL v2 — Distributed Unmanned Swarm Non-Intrusive Test Orchestration
// Evolved from DRMS resource primitives & L1(phase) -> L2(task) -> L3(exec)
// Compatible with ANTLR 4.10.1 C++17 Runtime
// ============================================================================

script
    : caseHeader? topElement* EOF
    ;

caseHeader
    : CASE_KW STRING SEMI?
    ;

topElement
    : roleDecl
    | paramDecl
    | subscribeDecl
    | setupBlock
    | phaseBlock
    | cleanupBlock
    ;

roleDecl
    : ROLE_KW IDENT EQ (STRING | jsonArray) SEMI?
    ;

paramDecl
    : PARAM_KW IDENT EQ (literalValue | jsonArray) SEMI?
    ;

setupBlock
    : SETUP_KW (phaseClause (COMMA? phaseClause)*)? LBRACE phaseElement* RBRACE
    ;

phaseBlock
    : PHASE_KW STRING (phaseClause (COMMA? phaseClause)*)? LBRACE phaseElement* RBRACE
    ;

cleanupBlock
    : CLEANUP_KW (phaseClause (COMMA? phaseClause)*)? LBRACE phaseElement* RBRACE
    ;

phaseClause
    : BUDGET_KW durationVal
    | TARGET_KW (ROLE_KW | HOST_KW)
    ;

phaseElement
    : subscribeDecl
    | whenDecl
    | flowStmt
    ;

// Evolved from DRMS CREATE SUBSCRIPTION FROM: unified windowed attribute & DataTable observation
subscribeDecl
    : SUBSCRIBE_KW stepId? FROM_KW subscribeTargets (subClause (COMMA? subClause)*)? SEMI?
    ;

subscribeTargets
    : LBRACE pathExpr (COMMA? pathExpr)* COMMA? RBRACE
    | pathExpr
    ;

subClause
    : PERIOD_KW durationVal
    | START_KW durationVal BEFORE_KW stepId
    | DURATION_KW durationVal
    | SETUP_BUDGET_KW durationVal
    | WINDOW_KW LBRACKET durationVal COMMA durationVal RBRACKET (AFTER_KW stepId)?
    | UNTIL_KW LPAREN conditionExpr RPAREN
    ;

// Asynchronous background event watcher
whenDecl
    : WHEN_KW stepId? LPAREN conditionExpr RPAREN (COMMA? DELAY_KW durationVal)? LBRACE flowStmt+ RBRACE
    ;

flowStmt
    : retrieveAssignStmt
    | taskBlock
    | assertStmt
    | waitStmt
    | parallelBlock
    | ifBlock
    | optionalBlock
    ;

// Evolved from DRMS (Var = Retrieve /path): sequential runtime state / role retrieval
retrieveAssignStmt
    : IDENT EQ RETRIEVE_KW pathExpr SEMI?
    ;

// L2 Node Test Task packet dispatched to single host, role, or host list
taskBlock
    : TASK_KW stepId? ON_KW nodeTarget (taskClause (COMMA? taskClause)*)? LBRACE localOp+ RBRACE
    ;

taskClause
    : WINDOW_KW LBRACKET durationVal COMMA durationVal RBRACKET (AFTER_KW stepId)?
    | SYNC_KW LTE durationVal
    | ITEM_KW STRING
    ;

nodeTarget
    : LBRACKET nodeRef (COMMA nodeRef)* RBRACKET
    | nodeRef
    ;

nodeRef
    : IDENT
    | STRING
    | PARAM_REF
    ;

// L3 Node-local ordered resource primitive operations
localOp
    : EXEC_KW pathExpr (WITH_KW jsonObject)? (COMMA? GUARD_KW LPAREN conditionExpr RPAREN)? SEMI? # LocalExecOp
    | WAIT_KW durationVal SEMI?                                                                   # LocalWaitOp
    ;

// Center synchronization wait (non-scoring)
waitStmt
    : WAIT_KW stepId? durationVal SEMI?                                                          # WaitFixedStmt
    | WAIT_KW stepId? LPAREN conditionExpr RPAREN (COMMA? TIMEOUT_KW durationVal)? SEMI?         # WaitCondStmt
    ;

// Center 3-layer test verdict assertion
assertStmt
    : ASSERT_KW stepId? LPAREN conditionExpr RPAREN (assertClause (COMMA? assertClause)*)? SEMI?
    ;

assertClause
    : AFTER_KW stepId
    | WITHIN_KW durationVal
    | HOLD_KW durationVal
    | OBSERVE_KW durationVal
    | ITEM_KW STRING
    ;

parallelBlock
    : PARALLEL_KW stepId? STRING? (parallelClause (COMMA? parallelClause)*)? LBRACE flowStmt+ RBRACE
    ;

parallelClause
    : SYNC_KW LTE durationVal
    | WINDOW_KW LBRACKET durationVal COMMA durationVal RBRACKET (AFTER_KW stepId)?
    | ITEM_KW STRING
    ;

ifBlock
    : IF_KW stepId? LPAREN conditionExpr RPAREN LBRACE flowStmt* RBRACE elseClause?
    ;

elseClause
    : ELSE_KW LBRACE flowStmt* RBRACE
    | ELSE_KW ifBlock
    ;

optionalBlock
    : OPTIONAL_KW stepId? STRING LBRACE flowStmt+ RBRACE
    ;

conditionExpr
    : conditionExpr AND conditionExpr        # CondAnd
    | conditionExpr OR conditionExpr         # CondOr
    | LPAREN conditionExpr RPAREN            # CondParen
    | atomicCondition                        # CondAtom
    ;

atomicCondition
    : ABS_DIFF_KW LPAREN exprOperand COMMA exprOperand RPAREN LTE scalarNumber   # CondAbsDiff
    | pathExpr compareOp exprOperand                                             # CondCompare
    ;

exprOperand
    : pathExpr
    | literalValue
    ;

compareOp
    : EQEQ
    | EQ
    | NEQ
    | GTE
    | LTE
    | GT
    | LT
    | CONTAINS_KW
    ;

stepId
    : IDENT
    ;

pathExpr
    : RESOURCE_PATH
    | PARAM_REF
    ;

durationVal
    : DURATION_LIT
    | PARAM_DURATION_LIT
    | PARAM_REF
    | IDENT
    | INTEGER
    ;

scalarNumber
    : FLOAT
    | INTEGER
    | PARAM_REF
    | IDENT
    ;

jsonObject
    : LBRACE (jsonPair (COMMA jsonPair)* COMMA?)? RBRACE
    ;

jsonPair
    : jsonKey COLON jsonValue
    ;

jsonKey
    : STRING
    | IDENT
    | CASE_KW | ROLE_KW | PARAM_KW | SETUP_KW | PHASE_KW | CLEANUP_KW
    | BUDGET_KW | TARGET_KW | HOST_KW | SUBSCRIBE_KW | FROM_KW | PERIOD_KW
    | START_KW | BEFORE_KW | DURATION_KW | SETUP_BUDGET_KW | UNTIL_KW
    | WHEN_KW | DELAY_KW | RETRIEVE_KW | TASK_KW | ON_KW | WINDOW_KW
    | AFTER_KW | SYNC_KW | ITEM_KW | EXEC_KW | WITH_KW | GUARD_KW
    | WAIT_KW | TIMEOUT_KW | ASSERT_KW | WITHIN_KW | HOLD_KW | OBSERVE_KW
    | PARALLEL_KW | IF_KW | ELSE_KW | OPTIONAL_KW | ABS_DIFF_KW | CONTAINS_KW
    ;

jsonValue
    : STRING
    | DURATION_LIT
    | PARAM_DURATION_LIT
    | FLOAT
    | INTEGER
    | TRUE_KW
    | FALSE_KW
    | NULL_KW
    | PARAM_REF
    | RESOURCE_PATH
    | IDENT
    | jsonObject
    | jsonArray
    ;

jsonArray
    : LBRACKET (jsonValue (COMMA jsonValue)* COMMA?)? RBRACKET
    ;

literalValue
    : STRING
    | DURATION_LIT
    | PARAM_DURATION_LIT
    | FLOAT
    | INTEGER
    | TRUE_KW
    | FALSE_KW
    | NULL_KW
    | PARAM_REF
    | IDENT
    ;

// ============================================================================
// Lexer Rules (Pure English Keywords + CJK Resource Tree Path Support)
// ============================================================================

CASE_KW         : 'case' ;
ROLE_KW         : 'role' ;
PARAM_KW        : 'param' ;
SETUP_KW        : 'setup' ;
PHASE_KW        : 'phase' ;
CLEANUP_KW      : 'cleanup' ;
BUDGET_KW       : 'budget' ;
TARGET_KW       : 'target' ;
HOST_KW         : 'host' ;

SUBSCRIBE_KW    : 'subscribe' ;
FROM_KW         : 'from' ;
PERIOD_KW       : 'period' ;
START_KW        : 'start' ;
BEFORE_KW       : 'before' ;
DURATION_KW     : 'duration' ;
SETUP_BUDGET_KW : 'setup_budget' ;
UNTIL_KW        : 'until' ;

WHEN_KW         : 'when' ;
DELAY_KW        : 'delay' ;
RETRIEVE_KW     : 'retrieve' ;

TASK_KW         : 'task' ;
ON_KW           : 'on' ;
WINDOW_KW       : 'window' ;
AFTER_KW        : 'after' ;
SYNC_KW         : 'sync' ;
ITEM_KW         : 'item' ;

EXEC_KW         : 'exec' ;
WITH_KW         : 'with' ;
GUARD_KW        : 'guard' ;

WAIT_KW         : 'wait' ;
TIMEOUT_KW      : 'timeout' ;
ASSERT_KW       : 'assert' ;
WITHIN_KW       : 'within' ;
HOLD_KW         : 'hold' ;
OBSERVE_KW      : 'observe' ;

PARALLEL_KW     : 'parallel' ;
IF_KW           : 'if' ;
ELSE_KW         : 'else' ;
OPTIONAL_KW     : 'optional' ;

ABS_DIFF_KW     : 'abs_diff' ;
CONTAINS_KW     : 'contains' ;

TRUE_KW         : 'true' ;
FALSE_KW        : 'false' ;
NULL_KW         : 'null' ;

AND             : '&&' ;
OR              : '||' ;
EQEQ            : '==' ;
NEQ             : '!=' ;
GTE             : '>=' ;
LTE             : '<=' ;
EQ              : '=' ;
GT              : '>' ;
LT              : '<' ;

LBRACE          : '{' ;
RBRACE          : '}' ;
LBRACKET        : '[' ;
RBRACKET        : ']' ;
LPAREN          : '(' ;
RPAREN          : ')' ;
COMMA           : ',' ;
COLON           : ':' ;
SEMI            : ';' ;

fragment CJK          : [\u4e00-\u9fff\u3400-\u4dbf] ;
fragment PARAM_INLINE : '${' [a-zA-Z_][a-zA-Z0-9_]* '}' ;
fragment PATH_CHAR    : [a-zA-Z0-9_-] | CJK | PARAM_INLINE ;
fragment LIST_SEG     : '[' ~[\]/\r\n]+ ']' ;
fragment FIRST_SEG    : PATH_CHAR+ | LIST_SEG ;
fragment TABLE_SUFFIX
    : '.#rowCount'
    | '[' ~[\]\r\n]+ ']' ('.' PATH_CHAR+)?
    ;

RESOURCE_PATH
    : '/' FIRST_SEG ('/' PATH_CHAR+)+ TABLE_SUFFIX?
    ;

PARAM_DURATION_LIT : '${' [a-zA-Z_][a-zA-Z0-9_]* '}' ('ms' | 's') ;
PARAM_REF          : '${' [a-zA-Z_][a-zA-Z0-9_]* '}' ;
DURATION_LIT       : [0-9]+ ('.' [0-9]+)? ('ms' | 's') ;
FLOAT              : '-'? [0-9]+ '.' [0-9]+ ;
INTEGER            : '-'? [0-9]+ ;

STRING
    : '"' (~["\\\r\n] | '\\' .)* '"'
    | '\'' (~['\\\r\n] | '\\' .)* '\''
    ;

IDENT
    : ([a-zA-Z_] | CJK) ([a-zA-Z0-9_-] | CJK)*
    | [0-9]+ CJK ([a-zA-Z0-9_-] | CJK)*
    ;

WS            : [ \t\r\n]+ -> skip ;
DASH_COMMENT  : '--' ~[\r\n]* -> skip ;
HASH_COMMENT  : '#' ~[\r\n]* -> skip ;
SLASH_COMMENT : '//' ~[\r\n]* -> skip ;
BLOCK_COMMENT : '/*' .*? '*/' -> skip ;
