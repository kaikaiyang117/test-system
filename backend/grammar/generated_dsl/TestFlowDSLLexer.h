
// Generated from /home/mars/thesis-project/backend/grammar/TestFlowDSL.g4 by ANTLR 4.10.1

#pragma once


#include "antlr4-runtime.h"


namespace thesis_dsl {


class  TestFlowDSLLexer : public antlr4::Lexer {
public:
  enum {
    CASE_KW = 1, PARAM_KW = 2, STAGE_KW = 3, STAGE_SETUP = 4, STAGE_EXEC = 5, 
    STAGE_CLEANUP = 6, SAMPLE_KW = 7, PERIOD_KW = 8, STEP_KW = 9, CALL_KW = 10, 
    FAULT_KW = 11, WAIT_UNTIL_KW = 12, WAIT_KW = 13, TIMEOUT_KW = 14, DRMS_RAW_STMT = 15, 
    DRMS_KW = 16, ASSERT_KW = 17, WITHIN_KW = 18, HOLD_KW = 19, OBSERVE_KW = 20, 
    WINDOW_KW = 21, AFTER_KW = 22, WHEN_KW = 23, DELAY_KW = 24, PARALLEL_KW = 25, 
    IF_KW = 26, ELSE_KW = 27, CONTAINS_KW = 28, ERR_LE_KW = 29, TRUE_KW = 30, 
    FALSE_KW = 31, NULL_KW = 32, ARROW = 33, AND = 34, OR = 35, EQEQ = 36, 
    NEQ = 37, GTE = 38, LTE = 39, EQ = 40, GT = 41, LT = 42, LBRACE = 43, 
    RBRACE = 44, LBRACKET = 45, RBRACKET = 46, LPAREN = 47, RPAREN = 48, 
    COMMA = 49, COLON = 50, SEMI = 51, RESOURCE_PATH = 52, PARAM_DURATION_MS = 53, 
    PARAM_REF = 54, DURATION_MS = 55, FLOAT = 56, INTEGER = 57, STRING = 58, 
    IDENT = 59, WS = 60, HASH_COMMENT = 61, SLASH_COMMENT = 62, DASH_COMMENT = 63, 
    BLOCK_COMMENT = 64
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
