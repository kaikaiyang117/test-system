
// Generated from backend/grammar/TestFlowDSL.g4 by ANTLR 4.10.1

#pragma once


#include "antlr4-runtime.h"


namespace thesis_dsl {


class  TestFlowDSLLexer : public antlr4::Lexer {
public:
  enum {
    CASE_KW = 1, ROLE_KW = 2, PARAM_KW = 3, SETUP_KW = 4, PHASE_KW = 5, 
    CLEANUP_KW = 6, BUDGET_KW = 7, TARGET_KW = 8, HOST_KW = 9, SUBSCRIBE_KW = 10, 
    FROM_KW = 11, PERIOD_KW = 12, START_KW = 13, BEFORE_KW = 14, DURATION_KW = 15, 
    SETUP_BUDGET_KW = 16, UNTIL_KW = 17, WHEN_KW = 18, DELAY_KW = 19, RETRIEVE_KW = 20, 
    TASK_KW = 21, ON_KW = 22, WINDOW_KW = 23, AFTER_KW = 24, SYNC_KW = 25, 
    ITEM_KW = 26, EXEC_KW = 27, WITH_KW = 28, GUARD_KW = 29, WAIT_KW = 30, 
    TIMEOUT_KW = 31, ASSERT_KW = 32, WITHIN_KW = 33, HOLD_KW = 34, OBSERVE_KW = 35, 
    PARALLEL_KW = 36, IF_KW = 37, ELSE_KW = 38, OPTIONAL_KW = 39, ABS_DIFF_KW = 40, 
    CONTAINS_KW = 41, TRUE_KW = 42, FALSE_KW = 43, NULL_KW = 44, AND = 45, 
    OR = 46, EQEQ = 47, NEQ = 48, GTE = 49, LTE = 50, EQ = 51, GT = 52, 
    LT = 53, LBRACE = 54, RBRACE = 55, LBRACKET = 56, RBRACKET = 57, LPAREN = 58, 
    RPAREN = 59, COMMA = 60, COLON = 61, SEMI = 62, RESOURCE_PATH = 63, 
    PARAM_DURATION_LIT = 64, PARAM_REF = 65, DURATION_LIT = 66, FLOAT = 67, 
    INTEGER = 68, STRING = 69, IDENT = 70, WS = 71, DASH_COMMENT = 72, HASH_COMMENT = 73, 
    SLASH_COMMENT = 74, BLOCK_COMMENT = 75
  };

  explicit TestFlowDSLLexer(antlr4::CharStream *input);

  ~TestFlowDSLLexer() override;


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

}  // namespace thesis_dsl
