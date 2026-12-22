grammar DRMSCLI;

// ============================================================
// DRMS3.0 互操作模板语法 (SQL-like DSL)
// ANTLR 4.9.3 target
// ============================================================

CREATE:   'CREATE';
RETRIEVE: 'RETRIEVE' | 'Retrieve';
UPDATE:   'UPDATE'   | 'Update';
DELETE:   'DELETE';
START:    'START';
STOP:     'STOP';

ATTRIBUTE:        'Attribute';
DATA_TABLE:       'DataTable';
COMMAND:          'Command';
RESOURCE_OBJECT:  'ResourceObject';
RESOURCE_TREE:    'ResourceTree';
SUBSCRIPTION:     'Subscription' | 'SUBSCRIPTION';
DISCOVERY:        'Discovery'    | 'DISCOVERY';

RESOURCE:  'RESOURCE';
TO:        'TO';
TO_CACHE:  'TO_CACHE';
FROM:      'FROM';
WHERE:     'WHERE';
ON:        'ON';
AS:        'AS';
SERVICE:   'SERVICE';
COLUMNS:   'Columns';
EXECUTE: 'execute' | 'Execute';
WITH_KW:  'WITH' | 'With';
ARGS: 'args' | 'Args';
STATUS:    'STATUS';

BASIC_SERVICE: 'BasicService';
PAGINATION:    'Pagination';
SQLRETRIEVE:   'SQLRetrieve';

TRUE_VAL:  'true';
FALSE_VAL: 'false';

RESOURCE_NAME: 'resourceName';
TYPE: 'type';
READ_ONLY: 'readOnly';
DATA: 'data';
COLUMNS_COLON: 'columns';
DEPTH: 'depth';
RESOURCE_TYPES_LPAREN: 'resourceTypes';
EXCLUSION: 'exclusion';
LIMIT: 'limit';
OFFSET: 'offset';
LENGTHEN: 'length';
ORDER: 'order';
PATH: 'path';
SQL_CMD: 'sqlCmd';
UUID: 'uuid';
CONDITION: 'condition';
DESCRIPTION: 'description';
EVENT_TYPE: 'eventType';
NOTIFICATION_CONTENT_TYPE: 'notificationContentType';
NAME_KW: 'name';

UPDATED: 'updated';
CHILD_CREATE: 'childCreate';
CHILD_DELETE: 'childDelete';
DELETED: 'deleted';

MODIFIED_ATTRIBUTE: 'modifiedAttribute';
WHOLE_RESOURCE: 'wholeResource';
RESOURCE_STRUCTURE_ONLY: 'resourceStructureOnly';
REFERENCE_ONLY: 'referenceOnly';

DESCENDING: 'descending';
ASCENDING: 'ascending';

HAS_CHILDREN: 'hasChildren';
HAS_COLUMNS: 'hasColumns';

EQ:  '=';
NEQ: '!=';
LTE: '<=';
GTE: '>=';
LT:  '<';
GT:  '>';
AND: '&&';
OR:  '||';

LPAREN: '(';
RPAREN: ')';
LBRACE: '{';
RBRACE: '}';
LBRACKET: '[';
RBRACKET: ']';
COMMA: ',';
COLON: ':';
DOT: '.';
SEMI: ';';

INTEGER: [0-9]+;
FLOAT:   [0-9]+ '.' [0-9]+;
STRING: '"' (~["\\] | '\\' .)* '"' | '\'' (~['\\] | '\\' .)* '\'';

NAME: [a-zA-Z_\u4e00-\u9fff\u3400-\u4dbf][a-zA-Z0-9_\u4e00-\u9fff\u3400-\u4dbf]*;
RESOURCE_ID: '/' [a-zA-Z0-9:/._\u4e00-\u9fff\u3400-\u4dbf-]*;

WS: [ \t\r\n]+ -> skip;
LINE_COMMENT: '--' ~[\r\n]* -> skip;

// ===== PARSER RULES =====

program: (statement SEMI)* EOF;

statement
    : createStatement | retrieveStatement | updateStatement | deleteStatement
    | createSubscriptionStatement | deleteSubscriptionStatement
    | createDiscoveryStatement | deleteDiscoveryStatement
    | serviceStartStatement | serviceStopStatement
    | createResourceTreeStatement
    ;

// CREATE
createStatement
    : CREATE (ATTRIBUTE LPAREN attributeCreateParams RPAREN
             | DATA_TABLE LPAREN tableCreateParams RPAREN
             | COMMAND LPAREN tableCreateParams RPAREN
             | RESOURCE_OBJECT LPAREN resourceObjectCreateParams RPAREN)
      TO resourceId
    ;

attributeCreateParams: RESOURCE_NAME COLON stringVal (COMMA TYPE COLON dataType) (COMMA READ_ONLY COLON boolVal)? (COMMA DATA COLON stringVal)?;
resourceObjectCreateParams: RESOURCE_NAME COLON stringVal;
tableCreateParams: RESOURCE_NAME COLON stringVal COMMA COLUMNS_COLON COLON COLUMNS LPAREN keyTypePair (COMMA keyTypePair)* RPAREN;

// RETRIEVE
// Formats:  Retrieve FROM resourceId ...
//           RouteVar = Retrieve /path
retrieveStatement
    : (NAME EQ)? RETRIEVE (DISCOVERY (LPAREN discoveryArg (COMMA discoveryArg)* RPAREN)? FROM resourceId
                          | FROM resourceId (WHERE paginationParams)?
                          | resourceId)
      (TO resourceId | TO_CACHE STRING STRING)? serviceCallingStatement?
    ;

discoveryArg: DEPTH COLON INTEGER | RESOURCE_TYPES_LPAREN COLON LPAREN resourceTypeName (COMMA resourceTypeName)* RPAREN | EXCLUSION COLON resourceId | LIMIT COLON INTEGER;
paginationParams: PAGINATION LPAREN paginationArg (COMMA paginationArg)* RPAREN | SQLRETRIEVE LPAREN SQL_CMD COLON STRING RPAREN;
paginationArg: OFFSET COLON INTEGER | LENGTHEN COLON INTEGER | ORDER COLON (DESCENDING | ASCENDING);

serviceCallingStatement: SERVICE BASIC_SERVICE LPAREN PATH COLON STRING (COMMA paramsPair)* RPAREN;

// UPDATE (CMD execution)
// Formats:  Update /path/to/CMD/Execute;
//           Update /path/to/CMD/Execute With name: value, ...;
//           Update /path/to/CMD/execute(args);
updateStatement: UPDATE resourceId cmdArgs? (WITH_KW (LBRACE (namedValue (COMMA namedValue)*) RBRACE | namedValue (COMMA namedValue)*)?)?;
cmdArgs: LPAREN literalValue (COMMA literalValue)* RPAREN;

// Inline literal value types
literalValue: STRING | INTEGER | FLOAT | TRUE_VAL | FALSE_VAL | arrayLiteral | jsonObject | dotName | NAME;
dotName: NAME (DOT NAME)+;
namedValue: NAME COLON literalValue;
arrayLiteral: LBRACKET literalValue (COMMA literalValue)* RBRACKET;
jsonObject: LBRACE jsonPair (COMMA jsonPair)* RBRACE;
jsonPair: STRING COLON literalValue;

// DELETE
deleteStatement: DELETE RESOURCE resourceId;

// SUBSCRIPTION
createSubscriptionStatement: CREATE SUBSCRIPTION FROM (resourceId | statusRef) TO resourceId (LPAREN subscriptionParams RPAREN)?;
statusRef: STATUS LPAREN NAME RPAREN;
subscriptionParams: EVENT_TYPE COLON LPAREN eventType (COMMA eventType)* RPAREN (COMMA DESCRIPTION COLON stringVal)? COMMA NOTIFICATION_CONTENT_TYPE COLON contentType;
deleteSubscriptionStatement: DELETE SUBSCRIPTION ON resourceId (TO resourceId | TO_CACHE STRING STRING)?;

// DISCOVERY
createDiscoveryStatement: CREATE DISCOVERY LPAREN UUID COLON stringVal COMMA CONDITION COLON conditionStatement RPAREN ON resourceId (TO SERVICE serviceName)?;
deleteDiscoveryStatement: DELETE DISCOVERY LPAREN UUID COLON stringVal RPAREN;

conditionStatement: condition ((AND | OR) condition)*;
condition: value (EQ | LT GT | GT EQ? | NEQ) value | (HAS_CHILDREN | HAS_COLUMNS) LPAREN value (COMMA value)* RPAREN;

// SERVICE
serviceStartStatement: START serviceCallingStatement AS serviceName;
serviceStopStatement: STOP SERVICE serviceName;

// RESOURCE TREE
createResourceTreeStatement: CREATE RESOURCE_TREE LPAREN PATH COLON STRING COMMA NAME_KW COLON stringVal (COMMA stringVal COLON value)* RPAREN TO resourceId;

// Helpers
resourceId: NAME | RESOURCE_ID;
stringVal: STRING | NAME;
boolVal: TRUE_VAL | FALSE_VAL;
dataType: NAME;
resourceTypeName: NAME;
paramsPair: NAME COLON value;
keyTypePair: NAME COLON dataType;
value: STRING | INTEGER | FLOAT | TRUE_VAL | FALSE_VAL | NAME;
eventType: UPDATED | CHILD_CREATE | CHILD_DELETE | DELETED;
contentType: MODIFIED_ATTRIBUTE | WHOLE_RESOURCE | RESOURCE_STRUCTURE_ONLY | REFERENCE_ONLY;
serviceName: NAME;