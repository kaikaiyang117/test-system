grammar TestFlowDSL;

// ============================================================================
// 面向无人群分布式软件簇测试系统 — 正式测试流程脚本语法 (TestFlowDSL)
// 兼容 ANTLR 4.10.1 C++17 Runtime
// ============================================================================

script
    : caseHeader? paramDecl* stageBlock* EOF
    ;

caseHeader
    : CASE_KW textValue SEMI?
    ;

paramDecl
    : PARAM_KW IDENT EQ literalValue SEMI?
    ;

stageBlock
    : STAGE_KW stageName LBRACE stageElement* RBRACE
    | STAGE_KW stageName COLON? stageElement*
    ;

stageName
    : STAGE_SETUP
    | STAGE_EXEC
    | STAGE_CLEANUP
    ;

stageElement
    : sampleDecl
    | eventWatcherDecl
    | stageItem
    ;

sampleDecl
    : SAMPLE_KW nodeList PERIOD_KW durationVal LBRACE RESOURCE_PATH (COMMA? RESOURCE_PATH)* RBRACE
    | SAMPLE_KW nodeList PERIOD_KW durationVal COLON? RESOURCE_PATH+
    ;

// 后台异步事件触发器语法（阶段三 EventWatcher 联动支持）
// 示例：当 W1 (/root/1号无人艇/CRMS业务状态/双侧围控就绪 == 1) 延迟 200ms -> [2号无人艇] 注入故障 ...
//       当 W1 (/root/1号无人艇/CRMS业务状态/双侧围控就绪 == 1) 延迟 200ms -> 调用 /root/2号无人艇/... {}
eventWatcherDecl
    : WHEN_KW stepId? LPAREN conditionExpr RPAREN (DELAY_KW durationVal)?
      (ARROW bracketTarget? actionBody SEMI? | LBRACE stageItem* RBRACE)
    ;

stageItem
    : stepStmt
    | parallelBlock
    | ifBlock
    ;

// 相对时间轴约束子句（阶段三 TimelineController 联动支持）
// 示例：时间窗口 [14700ms, 15300ms] 相对 E2
timeWindowClause
    : WINDOW_KW LBRACKET durationVal COMMA durationVal RBRACKET (AFTER_KW stepId)?
    ;

stepStmt
    : STEP_KW stepId bracketTarget timeWindowClause? actionBody SEMI?
    ;

legacyBranchStmt
    : bracketTarget timeWindowClause? actionBody SEMI?
    ;

parallelBlock
    : PARALLEL_KW stepId STRING? LBRACE parallelItem* RBRACE
    | PARALLEL_KW stepId STRING? COLON? legacyBranchStmt+
    ;

parallelItem
    : stepStmt
    | legacyBranchStmt
    ;

ifBlock
    : IF_KW stepId? LPAREN conditionExpr RPAREN LBRACE stageItem* RBRACE elseClause?
    ;

elseClause
    : ELSE_KW LBRACE stageItem* RBRACE
    | ELSE_KW ifBlock
    ;

actionBody
    : callAction
    | faultAction
    | waitAction
    | waitUntilAction
    | drmsAction
    | assertAction
    ;

callAction
    : CALL_KW pathExpr jsonObject? STRING?
    ;

faultAction
    : FAULT_KW pathExpr jsonObject? STRING?
    ;

waitAction
    : WAIT_KW durationVal STRING?
    ;

waitUntilAction
    : WAIT_UNTIL_KW pathExpr compareOp literalValue TIMEOUT_KW durationVal STRING?
    ;

drmsAction
    : DRMS_RAW_STMT
    | DRMS_KW COLON? STRING
    ;

assertAction
    : ASSERT_KW conditionExpr assertTiming? observeClause? STRING?
    ;

assertTiming
    : WITHIN_KW durationVal
    | HOLD_KW durationVal
    ;

// 扩展观察期子句（阶段三分层结果判定联动支持）
observeClause
    : OBSERVE_KW durationVal
    ;

conditionExpr
    : conditionExpr AND conditionExpr        # CondAnd
    | conditionExpr OR conditionExpr         # CondOr
    | LPAREN conditionExpr RPAREN            # CondParen
    | atomicCondition                        # CondAtom
    ;

atomicCondition
    : pathExpr ERR_LE_KW pathExpr COLON scalarNumber   # CondAbsDiff
    | pathExpr compareOp literalValue                  # CondCompare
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

nodeList
    : LBRACKET nodeRef (COMMA nodeRef)* RBRACKET
    ;

bracketTarget
    : LBRACKET nodeRef RBRACKET
    ;

nodeRef
    : IDENT
    | STRING
    | PARAM_REF
    ;

stepId
    : IDENT
    | INTEGER
    ;

pathExpr
    : RESOURCE_PATH
    | PARAM_REF
    | STRING
    ;

durationVal
    : DURATION_MS
    | PARAM_DURATION_MS
    | PARAM_REF
    | INTEGER
    ;

scalarNumber
    : FLOAT
    | INTEGER
    | PARAM_REF
    ;

textValue
    : STRING
    | IDENT
    | PARAM_REF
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
    | CASE_KW
    | PARAM_KW
    | STAGE_KW
    | SAMPLE_KW
    | PERIOD_KW
    | STEP_KW
    | TIMEOUT_KW
    | DELAY_KW
    | CONTAINS_KW
    | OBSERVE_KW
    | WINDOW_KW
    | AFTER_KW
    ;

jsonValue
    : STRING
    | FLOAT
    | INTEGER
    | TRUE_KW
    | FALSE_KW
    | NULL_KW
    | PARAM_REF
    | DURATION_MS
    | PARAM_DURATION_MS
    | RESOURCE_PATH
    | jsonObject
    | jsonArray
    ;

jsonArray
    : LBRACKET (jsonValue (COMMA jsonValue)* COMMA?)? RBRACKET
    ;

literalValue
    : STRING
    | FLOAT
    | INTEGER
    | TRUE_KW
    | FALSE_KW
    | NULL_KW
    | PARAM_REF
    | DURATION_MS
    | PARAM_DURATION_MS
    | RESOURCE_PATH
    | IDENT
    ;

// ============================================================================
// Lexer Rules
// ============================================================================

CASE_KW       : '用例' ;
PARAM_KW      : '参数' ;
STAGE_KW      : '阶段' ;
STAGE_SETUP   : '环境准备' ;
STAGE_EXEC    : '测试执行' ;
STAGE_CLEANUP : '环境清理' ;

SAMPLE_KW     : '采样' ;
PERIOD_KW     : '周期' ;
STEP_KW       : '步骤' ;
CALL_KW       : '调用' ;
FAULT_KW      : '注入故障' ;
WAIT_UNTIL_KW : '等待直到' ;
WAIT_KW       : '等待' ;
TIMEOUT_KW    : '超时' ;

DRMS_RAW_STMT : 'DRMS语句' [ \t]* ':' [ \t]* (~[;\r\n{}] | '{' ~[\r\n{}]* '}')+ ';'? ;
DRMS_KW       : 'DRMS语句' ;

ASSERT_KW     : '断言' ;
WITHIN_KW     : '限时' ;
HOLD_KW       : '保持' ;
OBSERVE_KW    : '扩展观察' | '观察' ;

WINDOW_KW     : '时间窗口' | '窗口' ;
AFTER_KW      : '相对' | '依赖' ;
WHEN_KW       : '当' ;
DELAY_KW      : '延迟' ;

PARALLEL_KW   : '并发步骤' | '并发' ;
IF_KW         : '如果' ;
ELSE_KW       : '否则' ;

CONTAINS_KW   : 'contains' | '包含' ;
ERR_LE_KW     : '误差<=' ;

TRUE_KW       : 'true' ;
FALSE_KW      : 'false' ;
NULL_KW       : 'null' ;

ARROW         : '->' ;
AND           : '&&' ;
OR            : '||' ;
EQEQ          : '==' ;
NEQ           : '!=' ;
GTE           : '>=' ;
LTE           : '<=' ;
EQ            : '=' ;
GT            : '>' ;
LT            : '<' ;

LBRACE        : '{' ;
RBRACE        : '}' ;
LBRACKET      : '[' ;
RBRACKET      : ']' ;
LPAREN        : '(' ;
RPAREN        : ')' ;
COMMA         : ',' ;
COLON         : ':' ;
SEMI          : ';' ;

fragment CJK          : [\u4e00-\u9fff\u3400-\u4dbf] ;
fragment PARAM_INLINE : '${' [a-zA-Z_][a-zA-Z0-9_]* '}' ;
fragment PATH_CHAR    : [a-zA-Z0-9_-] | CJK | PARAM_INLINE ;
fragment TABLE_SUFFIX
    : '.#rowCount'
    | '[' ~[\]\r\n]+ ']' ('.' PATH_CHAR+)?
    ;

RESOURCE_PATH     : '/root' ('/' PATH_CHAR+)+ TABLE_SUFFIX? ;

PARAM_DURATION_MS : '${' [a-zA-Z_][a-zA-Z0-9_]* '}' 'ms' ;
PARAM_REF         : '${' [a-zA-Z_][a-zA-Z0-9_]* '}' ;
DURATION_MS       : [0-9]+ 'ms' ;
FLOAT             : '-'? [0-9]+ '.' [0-9]+ ;
INTEGER           : '-'? [0-9]+ ;

STRING
    : '"' (~["\\\r\n] | '\\' .)* '"'
    | '\'' (~['\\\r\n] | '\\' .)* '\''
    ;

IDENT
    : ([a-zA-Z_] | CJK) ([a-zA-Z0-9_-] | CJK)*
    | [0-9]+ CJK ([a-zA-Z0-9_-] | CJK)*
    ;

WS            : [ \t\r\n]+ -> skip ;
HASH_COMMENT  : '#' ~[\r\n]* -> skip ;
SLASH_COMMENT : '//' ~[\r\n]* -> skip ;
DASH_COMMENT  : '--' ~[\r\n]* -> skip ;
BLOCK_COMMENT : '/*' .*? '*/' -> skip ;
