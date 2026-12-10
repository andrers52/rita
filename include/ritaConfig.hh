/*
 * C++ convenience layer for Rita configuration.
 * This wraps the C definitions from ritaConfig.h with helper methods for
 * defaults, environment loading, and sanitization.
 *
 * It stays in a separate .hh file because C compilers cannot parse C++ class
 * declarations.
 */
/* **************************** RITA CONFIG (C++) ************************************* */

#pragma once

#include <ritaConfig.h>

class RitaConfig
{
public:
  static ritaEnvConfig defaults();
  static ritaEnvConfig fromEnvironment();
  static ritaEnvConfig sanitize(const ritaEnvConfig &rawConfig);
};
