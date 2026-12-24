#pragma once

#define DX_MAKE(expr, err)                                                                                                                 \
  do { /* NOLINT */                                                                                                                        \
    HRESULT hr_ = expr;                                                                                                                    \
    if (FAILED(hr_))                                                                                                                       \
      err /* NOLINT */                                                                                                                     \
  } while (false) // NOLINT

#define DX_CREATE(var, expr, err)                                                                                                          \
  auto var##res = expr;                                                                                                                    \
  if (!var##res.has_value()) {                                                                                                             \
    return err;                                                                                                                            \
  }                                                                                                                                        \
  auto& var = var##res.value(); /* NOLINT */