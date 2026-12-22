
// Generated from DRMSCLI.g4 by ANTLR 4.10.1

#pragma once


#include "antlr4-runtime.h"




class  DRMSCLILexer : public antlr4::Lexer {
public:
  enum {
    CREATE = 1, RETRIEVE = 2, UPDATE = 3, DELETE = 4, START = 5, STOP = 6, 
    ATTRIBUTE = 7, DATA_TABLE = 8, COMMAND = 9, RESOURCE_OBJECT = 10, RESOURCE_TREE = 11, 
    SUBSCRIPTION = 12, DISCOVERY = 13, RESOURCE = 14, TO = 15, TO_CACHE = 16, 
    FROM = 17, WHERE = 18, ON = 19, AS = 20, SERVICE = 21, COLUMNS = 22, 
    EXECUTE = 23, WITH_KW = 24, ARGS = 25, STATUS = 26, BASIC_SERVICE = 27, 
    PAGINATION = 28, SQLRETRIEVE = 29, TRUE_VAL = 30, FALSE_VAL = 31, RESOURCE_NAME = 32, 
    TYPE = 33, READ_ONLY = 34, DATA = 35, COLUMNS_COLON = 36, DEPTH = 37, 
    RESOURCE_TYPES_LPAREN = 38, EXCLUSION = 39, LIMIT = 40, OFFSET = 41, 
    LENGTHEN = 42, ORDER = 43, PATH = 44, SQL_CMD = 45, UUID = 46, CONDITION = 47, 
    DESCRIPTION = 48, EVENT_TYPE = 49, NOTIFICATION_CONTENT_TYPE = 50, NAME_KW = 51, 
    UPDATED = 52, CHILD_CREATE = 53, CHILD_DELETE = 54, DELETED = 55, MODIFIED_ATTRIBUTE = 56, 
    WHOLE_RESOURCE = 57, RESOURCE_STRUCTURE_ONLY = 58, REFERENCE_ONLY = 59, 
    DESCENDING = 60, ASCENDING = 61, HAS_CHILDREN = 62, HAS_COLUMNS = 63, 
    EQ = 64, NEQ = 65, LTE = 66, GTE = 67, LT = 68, GT = 69, AND = 70, OR = 71, 
    LPAREN = 72, RPAREN = 73, LBRACE = 74, RBRACE = 75, LBRACKET = 76, RBRACKET = 77, 
    COMMA = 78, COLON = 79, DOT = 80, SEMI = 81, INTEGER = 82, FLOAT = 83, 
    STRING = 84, NAME = 85, RESOURCE_ID = 86, WS = 87, LINE_COMMENT = 88
  };

  explicit DRMSCLILexer(antlr4::CharStream *input);

  ~DRMSCLILexer() override;


  std::string getGrammarFileName() const override;

  const std::vector<std::string>& getRuleNames() const override;

  const std::vector<std::string>& getChannelNames() const override;

  const std::vector<std::string>& getModeNames() const override;

  const antlr4::dfa::Vocabulary& getVocabulary() const override;

  antlr4::atn::SerializedATNView getSerializedATN() const override;

  const antlr4::atn::ATN& getATN() const override;

  // By default the static state used to implement the lexer is lazily initialized during the first
  // call to the constructor. You can call this function if you wish to initialize the static state
  // ahead of time.
  static void initialize();

private:

  // Individual action functions triggered by action() above.

  // Individual semantic predicate functions triggered by sempred() above.

};

