// SPDX-License-Identifier: GPL-3.0-or-later
// Ported from OpenCV 5.1.0 (Apache-2.0); not linked. Credit: THIRD_PARTY_NOTICES.md.

#include "itb/numeric/colour/opencv_soft_math.hpp"

#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>

#include "itb/core/error.hpp"

// Port of OpenCV 5.1.0 modules/core/src/softfloat.cpp (Apache-2.0): f32_cbrt, f64_exp, f64_log and the branch of
// f64_pow for a positive base and a non-integer exponent, with OpenCV's constants and tables bit for bit. SoftFloat's +
// - * / and conversions are IEEE operations rounded to nearest, which double and float give (no contraction:
// PLAN.md 4.4); cvRound and f64_roundToInt round half to even, which std::lrint and std::nearbyint do in the default
// rounding mode.

namespace itb::numeric {
namespace {

// IEEE 754 binary32 and binary64 fields.
constexpr unsigned FLOAT_SIGN_SHIFT = 31;
constexpr unsigned FLOAT_EXPONENT_SHIFT = 23;
constexpr std::uint32_t FLOAT_EXPONENT_MASK = 0xFFU;
constexpr std::uint32_t FLOAT_FRACTION_MASK = 0x7FFFFFU;
constexpr std::uint32_t FLOAT_MAGNITUDE_MASK = 0x7FFFFFFFU;
constexpr int FLOAT_EXPONENT_BIAS = 127;
constexpr unsigned DOUBLE_EXPONENT_SHIFT = 52;
constexpr std::uint64_t DOUBLE_EXPONENT_MASK = 0x7FFU;
constexpr std::uint64_t DOUBLE_FRACTION_MASK = 0xFFFFFFFFFFFFFU;
constexpr int DOUBLE_EXPONENT_BIAS = 1023;
constexpr unsigned FRACTION_WIDTH_DIFFERENCE = 29;  // 52 - 23 fraction bits

/// SoftFloat's packToF32UI / packToF64UI: the fields added up (as OpenCV does), not or-ed.
constexpr std::uint32_t pack_float_bits(std::uint32_t sign, int biased_exponent, std::uint32_t fraction) {
    return (sign << FLOAT_SIGN_SHIFT) + (static_cast<std::uint32_t>(biased_exponent) << FLOAT_EXPONENT_SHIFT) +
           fraction;
}

constexpr double double_from_fields(int biased_exponent, std::uint64_t fraction) {
    return std::bit_cast<double>((static_cast<std::uint64_t>(biased_exponent) << DOUBLE_EXPONENT_SHIFT) + fraction);
}

constexpr double double_from_bits(std::uint64_t bits) {
    return std::bit_cast<double>(bits);
}

// f32_cbrt: a quartic rational polynomial with error < 2^-24 on [0.125, 1), coefficients from the highest power down.
constexpr auto CUBE_ROOT_NUMERATOR = std::to_array<double>({
    double_from_bits(0x4046a09e6653ba70U),  // 45.2548339756803022511987494
    double_from_bits(0x406808f46c6116e0U),  // 192.2798368355061050458134625
    double_from_bits(0x405dca97439cae14U),  // 119.1654824285581628956914143
    double_from_bits(0x402add70d2827500U),  // 13.43250139086239872172837314
    double_from_bits(0x3fc4f15f83f55d2dU),  // 0.1636161226585754240958355063
});
constexpr auto CUBE_ROOT_DENOMINATOR = std::to_array<double>({
    double_from_bits(0x402d9e20660edb21U),  // 14.80884093219134573786480845
    double_from_bits(0x4062ff15c0285815U),  // 151.9714051044435648658557668
    double_from_bits(0x406510d06a8112ceU),  // 168.5254414101568283957668343
    double_from_bits(0x4040fecbc9e2c375U),  // 33.9905941350215598754191872
    1.0,
});
constexpr int CUBE_ROOT_EXPONENT_STEP = 3;

/// ((c0 * x + c1) * x + c2) ... in that order, as OpenCV writes its polynomials.
template <std::size_t CoefficientCount>
double evaluate_polynomial(const std::array<double, CoefficientCount>& coefficients, double argument) {
    double value = coefficients.at(0);
    for (std::size_t index = 1; index < CoefficientCount; ++index) {
        value = (value * argument) + coefficients.at(index);
    }
    return value;
}

// f64_exp: 2^(x / ln 2) as 2^integer * the table entry of the next 6 fraction bits * a polynomial of the rest.
constexpr unsigned EXP_TABLE_SCALE_BITS = 6;
constexpr int EXP_TABLE_STEPS = static_cast<int>(1U << EXP_TABLE_SCALE_BITS);
constexpr std::uint32_t EXP_TABLE_MASK = (1U << EXP_TABLE_SCALE_BITS) - 1;
constexpr double EXP_TABLE_STEPS_PER_UNIT = EXP_TABLE_STEPS;
constexpr double EXP_POLYNOMIAL_SCALE = double_from_bits(0x3f83ce0f3e46f431U);                     // EXPPOLY_32F_A0
constexpr double EXP_PRESCALE = double_from_bits(0x3ff71547652b82feU) * EXP_TABLE_STEPS_PER_UNIT;  // 64 / ln 2
constexpr double EXP_POSTSCALE = 1.0 / EXP_TABLE_STEPS_PER_UNIT;
constexpr auto EXP_POLYNOMIAL = std::to_array<double>({
    double_from_bits(0x3f55e7aa1566c2a4U) / EXP_POLYNOMIAL_SCALE,  // 0.13369713757180123244806654839424e-2
    double_from_bits(0x3f83b2a72b4f3cd3U) / EXP_POLYNOMIAL_SCALE,  // 0.96180973140732918010002372686186e-2
    double_from_bits(0x3fac6b08d81fec75U) / EXP_POLYNOMIAL_SCALE,  // 0.55504108793649567998466049042729e-1
    double_from_bits(0x3fcebfbdff82a45aU) / EXP_POLYNOMIAL_SCALE,  // 0.24022650695886477918181338054308
    double_from_bits(0x3fe62e42fefa39f1U) / EXP_POLYNOMIAL_SCALE,  // 0.69314718055994546743029643825322
    1.0 / EXP_POLYNOMIAL_SCALE,
});
// 2^(k / 64) for k = 0 .. 63 (OpenCV's expTab).
constexpr auto EXP_TABLE = std::to_array<std::uint64_t>({
    0x3ff0000000000000U, 0x3ff02c9a3e778061U, 0x3ff059b0d3158574U, 0x3ff0874518759bc8U, 0x3ff0b5586cf9890fU,
    0x3ff0e3ec32d3d1a2U, 0x3ff11301d0125b51U, 0x3ff1429aaea92de0U, 0x3ff172b83c7d517bU, 0x3ff1a35beb6fcb75U,
    0x3ff1d4873168b9aaU, 0x3ff2063b88628cd6U, 0x3ff2387a6e756238U, 0x3ff26b4565e27cddU, 0x3ff29e9df51fdee1U,
    0x3ff2d285a6e4030bU, 0x3ff306fe0a31b715U, 0x3ff33c08b26416ffU, 0x3ff371a7373aa9cbU, 0x3ff3a7db34e59ff7U,
    0x3ff3dea64c123422U, 0x3ff4160a21f72e2aU, 0x3ff44e086061892dU, 0x3ff486a2b5c13cd0U, 0x3ff4bfdad5362a27U,
    0x3ff4f9b2769d2ca7U, 0x3ff5342b569d4f82U, 0x3ff56f4736b527daU, 0x3ff5ab07dd485429U, 0x3ff5e76f15ad2148U,
    0x3ff6247eb03a5585U, 0x3ff6623882552225U, 0x3ff6a09e667f3bcdU, 0x3ff6dfb23c651a2fU, 0x3ff71f75e8ec5f74U,
    0x3ff75feb564267c9U, 0x3ff7a11473eb0187U, 0x3ff7e2f336cf4e62U, 0x3ff82589994cce13U, 0x3ff868d99b4492edU,
    0x3ff8ace5422aa0dbU, 0x3ff8f1ae99157736U, 0x3ff93737b0cdc5e5U, 0x3ff97d829fde4e50U, 0x3ff9c49182a3f090U,
    0x3ffa0c667b5de565U, 0x3ffa5503b23e255dU, 0x3ffa9e6b5579fdbfU, 0x3ffae89f995ad3adU, 0x3ffb33a2b84f15fbU,
    0x3ffb7f76f2fb5e47U, 0x3ffbcc1e904bc1d2U, 0x3ffc199bdd85529cU, 0x3ffc67f12e57d14bU, 0x3ffcb720dcef9069U,
    0x3ffd072d4a07897cU, 0x3ffd5818dcfba487U, 0x3ffda9e603db3285U, 0x3ffdfc97337b9b5fU, 0x3ffe502ee78b3ff6U,
    0x3ffea4afa2a490daU, 0x3ffefa1bee615a27U, 0x3fff50765b6e4540U, 0x3fffa7c1819e90d8U,
});

// f64_log: log(2^e * (1 + f)) = e ln 2 + log(1 + the first 8 bits of f) + a polynomial of the rest.
constexpr unsigned LOG_TABLE_SCALE_BITS = 8;
constexpr std::uint64_t LOG_TABLE_INDEX_MASK = (1U << LOG_TABLE_SCALE_BITS) - 1;
constexpr unsigned LOG_REST_BITS = DOUBLE_EXPONENT_SHIFT - LOG_TABLE_SCALE_BITS;
constexpr std::uint64_t LOG_REST_MASK = (std::uint64_t{1} << LOG_REST_BITS) - 1;
constexpr std::uint64_t LOG_LAST_INDEX = LOG_TABLE_INDEX_MASK;
constexpr double LOG_LAST_INDEX_CORRECTION = -1.0 / 512.0;  // OpenCV's fix for its last table entry
constexpr double NATURAL_LOG_OF_TWO = double_from_bits(0x3fe62e42fefa39efU);
// The series of log(1 + x): even powers of x times x^2, odd ones times x (OpenCV's A0, A2, A4, A6 and A1, A3, A5, A7).
constexpr auto LOG_EVEN_POLYNOMIAL = std::to_array<double>({-1.0 / 8.0, -1.0 / 6.0, -1.0 / 4.0, -1.0 / 2.0});
constexpr auto LOG_ODD_POLYNOMIAL = std::to_array<double>({1.0 / 7.0, 1.0 / 5.0, 1.0 / 3.0, 1.0});
// Pairs (log(1 + k / 256), 1 / (1 + k / 256)) for k = 0 .. 255 (OpenCV's icvLogTab).
constexpr auto LOG_TABLE = std::to_array<std::uint64_t>({
    0x0000000000000000U, 0x3ff0000000000000U, 0x3f6ff00aa2b10bc0U, 0x3fefe01fe01fe020U, 0x3f7fe02a6b106788U,
    0x3fefc07f01fc07f0U, 0x3f87dc475f810a76U, 0x3fefa11caa01fa12U, 0x3f8fc0a8b0fc03e3U, 0x3fef81f81f81f820U,
    0x3f93cea44346a574U, 0x3fef6310aca0dbb5U, 0x3f97b91b07d5b11aU, 0x3fef44659e4a4271U, 0x3f9b9fc027af9197U,
    0x3fef25f644230ab5U, 0x3f9f829b0e783300U, 0x3fef07c1f07c1f08U, 0x3fa1b0d98923d97fU, 0x3feee9c7f8458e02U,
    0x3fa39e87b9febd5fU, 0x3feecc07b301ecc0U, 0x3fa58a5bafc8e4d4U, 0x3feeae807aba01ebU, 0x3fa77458f632dcfcU,
    0x3fee9131abf0b767U, 0x3fa95c830ec8e3ebU, 0x3fee741aa59750e4U, 0x3fab42dd711971beU, 0x3fee573ac901e574U,
    0x3fad276b8adb0b52U, 0x3fee3a9179dc1a73U, 0x3faf0a30c01162a6U, 0x3fee1e1e1e1e1e1eU, 0x3fb075983598e471U,
    0x3fee01e01e01e01eU, 0x3fb16536eea37ae0U, 0x3fede5d6e3f8868aU, 0x3fb253f62f0a1416U, 0x3fedca01dca01dcaU,
    0x3fb341d7961bd1d0U, 0x3fedae6076b981dbU, 0x3fb42edcbea646f0U, 0x3fed92f2231e7f8aU, 0x3fb51b073f06183fU,
    0x3fed77b654b82c34U, 0x3fb60658a93750c3U, 0x3fed5cac807572b2U, 0x3fb6f0d28ae56b4bU, 0x3fed41d41d41d41dU,
    0x3fb7da766d7b12ccU, 0x3fed272ca3fc5b1aU, 0x3fb8c345d6319b20U, 0x3fed0cb58f6ec074U, 0x3fb9ab42462033acU,
    0x3fecf26e5c44bfc6U, 0x3fba926d3a4ad563U, 0x3fecd85689039b0bU, 0x3fbb78c82bb0eda1U, 0x3fecbe6d9601cbe7U,
    0x3fbc5e548f5bc743U, 0x3feca4b3055ee191U, 0x3fbd4313d66cb35dU, 0x3fec8b265afb8a42U, 0x3fbe27076e2af2e5U,
    0x3fec71c71c71c71cU, 0x3fbf0a30c01162a6U, 0x3fec5894d10d4986U, 0x3fbfec9131dbeabaU, 0x3fec3f8f01c3f8f0U,
    0x3fc0671512ca596eU, 0x3fec26b5392ea01cU, 0x3fc0d77e7cd08e59U, 0x3fec0e070381c0e0U, 0x3fc14785846742acU,
    0x3febf583ee868d8bU, 0x3fc1b72ad52f67a0U, 0x3febdd2b899406f7U, 0x3fc2266f190a5acbU, 0x3febc4fd65883e7bU,
    0x3fc29552f81ff523U, 0x3febacf914c1bad0U, 0x3fc303d718e47fd2U, 0x3feb951e2b18ff23U, 0x3fc371fc201e8f74U,
    0x3feb7d6c3dda338bU, 0x3fc3dfc2b0ecc629U, 0x3feb65e2e3beee05U, 0x3fc44d2b6ccb7d1eU, 0x3feb4e81b4e81b4fU,
    0x3fc4ba36f39a55e5U, 0x3feb37484ad806ceU, 0x3fc526e5e3a1b437U, 0x3feb2036406c80d9U, 0x3fc59338d9982085U,
    0x3feb094b31d922a4U, 0x3fc5ff3070a793d3U, 0x3feaf286bca1af28U, 0x3fc66acd4272ad50U, 0x3feadbe87f94905eU,
    0x3fc6d60fe719d21cU, 0x3feac5701ac5701bU, 0x3fc740f8f54037a4U, 0x3feaaf1d2f87ebfdU, 0x3fc7ab890210d909U,
    0x3fea98ef606a63beU, 0x3fc815c0a14357eaU, 0x3fea82e65130e159U, 0x3fc87fa06520c910U, 0x3fea6d01a6d01a6dU,
    0x3fc8e928de886d40U, 0x3fea574107688a4aU, 0x3fc9525a9cf456b4U, 0x3fea41a41a41a41aU, 0x3fc9bb362e7dfb83U,
    0x3fea2c2a87c51ca0U, 0x3fca23bc1fe2b563U, 0x3fea16d3f97a4b02U, 0x3fca8becfc882f18U, 0x3fea01a01a01a01aU,
    0x3fcaf3c94e80bff2U, 0x3fe9ec8e951033d9U, 0x3fcb5b519e8fb5a4U, 0x3fe9d79f176b682dU, 0x3fcbc286742d8cd6U,
    0x3fe9c2d14ee4a102U, 0x3fcc2968558c18c0U, 0x3fe9ae24ea5510daU, 0x3fcc8ff7c79a9a21U, 0x3fe999999999999aU,
    0x3fccf6354e09c5dcU, 0x3fe9852f0d8ec0ffU, 0x3fcd5c216b4fbb91U, 0x3fe970e4f80cb872U, 0x3fcdc1bca0abec7dU,
    0x3fe95cbb0be377aeU, 0x3fce27076e2af2e5U, 0x3fe948b0fcd6e9e0U, 0x3fce8c0252aa5a5fU, 0x3fe934c67f9b2ce6U,
    0x3fcef0adcbdc5936U, 0x3fe920fb49d0e229U, 0x3fcf550a564b7b37U, 0x3fe90d4f120190d5U, 0x3fcfb9186d5e3e2aU,
    0x3fe8f9c18f9c18faU, 0x3fd00e6c45ad501cU, 0x3fe8e6527af1373fU, 0x3fd0402594b4d040U, 0x3fe8d3018d3018d3U,
    0x3fd071b85fcd590dU, 0x3fe8bfce8062ff3aU, 0x3fd0a324e27390e3U, 0x3fe8acb90f6bf3aaU, 0x3fd0d46b579ab74bU,
    0x3fe899c0f601899cU, 0x3fd1058bf9ae4ad5U, 0x3fe886e5f0abb04aU, 0x3fd136870293a8b0U, 0x3fe87427bcc092b9U,
    0x3fd1675cababa60eU, 0x3fe8618618618618U, 0x3fd1980d2dd4236fU, 0x3fe84f00c2780614U, 0x3fd1c898c16999faU,
    0x3fe83c977ab2beddU, 0x3fd1f8ff9e48a2f2U, 0x3fe82a4a0182a4a0U, 0x3fd22941fbcf7965U, 0x3fe8181818181818U,
    0x3fd2596010df7639U, 0x3fe8060180601806U, 0x3fd2895a13de86a3U, 0x3fe7f405fd017f40U, 0x3fd2b9303ab89d24U,
    0x3fe7e225515a4f1dU, 0x3fd2e8e2bae11d30U, 0x3fe7d05f417d05f4U, 0x3fd31871c9544184U, 0x3fe7beb3922e017cU,
    0x3fd347dd9a987d54U, 0x3fe7ad2208e0ecc3U, 0x3fd3772662bfd85aU, 0x3fe79baa6bb6398bU, 0x3fd3a64c556945e9U,
    0x3fe78a4c8178a4c8U, 0x3fd3d54fa5c1f70fU, 0x3fe77908119ac60dU, 0x3fd404308686a7e3U, 0x3fe767dce434a9b1U,
    0x3fd432ef2a04e813U, 0x3fe756cac201756dU, 0x3fd4618bc21c5ec2U, 0x3fe745d1745d1746U, 0x3fd49006804009d0U,
    0x3fe734f0c541fe8dU, 0x3fd4be5f957778a0U, 0x3fe724287f46debcU, 0x3fd4ec9732600269U, 0x3fe713786d9c7c09U,
    0x3fd51aad872df82dU, 0x3fe702e05c0b8170U, 0x3fd548a2c3add262U, 0x3fe6f26016f26017U, 0x3fd5767717455a6cU,
    0x3fe6e1f76b4337c7U, 0x3fd5a42ab0f4cfe1U, 0x3fe6d1a62681c861U, 0x3fd5d1bdbf5809caU, 0x3fe6c16c16c16c17U,
    0x3fd5ff3070a793d3U, 0x3fe6b1490aa31a3dU, 0x3fd62c82f2b9c795U, 0x3fe6a13cd1537290U, 0x3fd659b57303e1f2U,
    0x3fe691473a88d0c0U, 0x3fd686c81e9b14aeU, 0x3fe6816816816817U, 0x3fd6b3bb2235943dU, 0x3fe6719f3601671aU,
    0x3fd6e08eaa2ba1e3U, 0x3fe661ec6a5122f9U, 0x3fd70d42e2789235U, 0x3fe6524f853b4aa3U, 0x3fd739d7f6bbd006U,
    0x3fe642c8590b2164U, 0x3fd7664e1239dbceU, 0x3fe63356b88ac0deU, 0x3fd792a55fdd47a2U, 0x3fe623fa77016240U,
    0x3fd7bede0a37afbfU, 0x3fe614b36831ae94U, 0x3fd7eaf83b82afc3U, 0x3fe6058160581606U, 0x3fd816f41da0d495U,
    0x3fe5f66434292dfcU, 0x3fd842d1da1e8b17U, 0x3fe5e75bb8d015e7U, 0x3fd86e919a330ba0U, 0x3fe5d867c3ece2a5U,
    0x3fd89a3386c1425aU, 0x3fe5c9882b931057U, 0x3fd8c5b7c858b48aU, 0x3fe5babcc647fa91U, 0x3fd8f11e873662c7U,
    0x3fe5ac056b015ac0U, 0x3fd91c67eb45a83dU, 0x3fe59d61f123ccaaU, 0x3fd947941c2116faU, 0x3fe58ed2308158edU,
    0x3fd972a341135158U, 0x3fe5805601580560U, 0x3fd99d958117e08aU, 0x3fe571ed3c506b3aU, 0x3fd9c86b02dc0862U,
    0x3fe56397ba7c52e2U, 0x3fd9f323ecbf984bU, 0x3fe5555555555555U, 0x3fda1dc064d5b995U, 0x3fe54725e6bb82feU,
    0x3fda484090e5bb0aU, 0x3fe5390948f40febU, 0x3fda72a4966bd9eaU, 0x3fe52aff56a8054bU, 0x3fda9cec9a9a0849U,
    0x3fe51d07eae2f815U, 0x3fdac718c258b0e4U, 0x3fe50f22e111c4c5U, 0x3fdaf1293247786bU, 0x3fe5015015015015U,
    0x3fdb1b1e0ebdfc5bU, 0x3fe4f38f62dd4c9bU, 0x3fdb44f77bcc8f62U, 0x3fe4e5e0a72f0539U, 0x3fdb6eb59d3cf35dU,
    0x3fe4d843bedc2c4cU, 0x3fdb9858969310fbU, 0x3fe4cab88725af6eU, 0x3fdbc1e08b0dad0aU, 0x3fe4bd3edda68fe1U,
    0x3fdbeb4d9da71b7bU, 0x3fe4afd6a052bf5bU, 0x3fdc149ff115f026U, 0x3fe4a27fad76014aU, 0x3fdc3dd7a7cdad4dU,
    0x3fe49539e3b2d067U, 0x3fdc66f4e3ff6ff7U, 0x3fe4880522014880U, 0x3fdc8ff7c79a9a21U, 0x3fe47ae147ae147bU,
    0x3fdcb8e0744d7ac9U, 0x3fe46dce34596066U, 0x3fdce1af0b85f3ebU, 0x3fe460cbc7f5cf9aU, 0x3fdd0a63ae721e64U,
    0x3fe453d9e2c776caU, 0x3fdd32fe7e00ebd5U, 0x3fe446f86562d9fbU, 0x3fdd5b7f9ae2c683U, 0x3fe43a2730abee4dU,
    0x3fdd83e7258a2f3eU, 0x3fe42d6625d51f87U, 0x3fddac353e2c5954U, 0x3fe420b5265e5951U, 0x3fddd46a04c1c4a0U,
    0x3fe4141414141414U, 0x3fddfc859906d5b5U, 0x3fe40782d10e6566U, 0x3fde24881a7c6c26U, 0x3fe3fb013fb013fbU,
    0x3fde4c71a8687704U, 0x3fe3ee8f42a5af07U, 0x3fde744261d68787U, 0x3fe3e22cbce4a902U, 0x3fde9bfa659861f5U,
    0x3fe3d5d991aa75c6U, 0x3fdec399d2468cc0U, 0x3fe3c995a47babe7U, 0x3fdeeb20c640ddf4U, 0x3fe3bd60d9232955U,
    0x3fdf128f5faf06ecU, 0x3fe3b13b13b13b14U, 0x3fdf39e5bc811e5bU, 0x3fe3a524387ac822U, 0x3fdf6123fa7028acU,
    0x3fe3991c2c187f63U, 0x3fdf884a36fe9ec2U, 0x3fe38d22d366088eU, 0x3fdfaf588f78f31eU, 0x3fe3813813813814U,
    0x3fdfd64f20f61571U, 0x3fe3755bd1c945eeU, 0x3fdffd2e0857f498U, 0x3fe3698df3de0748U, 0x3fe011fab125ff8aU,
    0x3fe35dce5f9f2af8U, 0x3fe02552a5a5d0feU, 0x3fe3521cfb2b78c1U, 0x3fe0389eefce633bU, 0x3fe34679ace01346U,
    0x3fe04bdf9da926d2U, 0x3fe33ae45b57bcb2U, 0x3fe05f14bd26459cU, 0x3fe32f5ced6a1dfaU, 0x3fe0723e5c1cdf40U,
    0x3fe323e34a2b10bfU, 0x3fe0855c884b450eU, 0x3fe3187758e9ebb6U, 0x3fe0986f4f573520U, 0x3fe30d190130d190U,
    0x3fe0ab76bece14d1U, 0x3fe301c82ac40260U, 0x3fe0be72e4252a82U, 0x3fe2f684bda12f68U, 0x3fe0d163ccb9d6b7U,
    0x3fe2eb4ea1fed14bU, 0x3fe0e44985d1cc8bU, 0x3fe2e025c04b8097U, 0x3fe0f7241c9b497dU, 0x3fe2d50a012d50a0U,
    0x3fe109f39e2d4c96U, 0x3fe2c9fb4d812ca0U, 0x3fe11cb81787ccf8U, 0x3fe2bef98e5a3711U, 0x3fe12f719593efbcU,
    0x3fe2b404ad012b40U, 0x3fe1422025243d44U, 0x3fe2a91c92f3c105U, 0x3fe154c3d2f4d5e9U, 0x3fe29e4129e4129eU,
    0x3fe1675cababa60eU, 0x3fe293725bb804a5U, 0x3fe179eabbd899a0U, 0x3fe288b01288b013U, 0x3fe18c6e0ff5cf06U,
    0x3fe27dfa38a1ce4dU, 0x3fe19ee6b467c96eU, 0x3fe27350b8812735U, 0x3fe1b154b57da29eU, 0x3fe268b37cd60127U,
    0x3fe1c3b81f713c24U, 0x3fe25e22708092f1U, 0x3fe1d610fe677003U, 0x3fe2539d7e9177b2U, 0x3fe1e85f5e7040d0U,
    0x3fe2492492492492U, 0x3fe1faa34b87094cU, 0x3fe23eb79717605bU, 0x3fe20cdcd192ab6dU, 0x3fe23456789abcdfU,
    0x3fe21f0bfc65beebU, 0x3fe22a0122a0122aU, 0x3fe23130d7bebf42U, 0x3fe21fb78121fb78U, 0x3fe2434b6f483933U,
    0x3fe21579804855e6U, 0x3fe2555bce98f7cbU, 0x3fe20b470c67c0d9U, 0x3fe26762013430dfU, 0x3fe2012012012012U,
    0x3fe2795e1289b11aU, 0x3fe1f7047dc11f70U, 0x3fe28b500df60782U, 0x3fe1ecf43c7fb84cU, 0x3fe29d37fec2b08aU,
    0x3fe1e2ef3b3fb874U, 0x3fe2af15f02640adU, 0x3fe1d8f5672e4abdU, 0x3fe2c0e9ed448e8bU, 0x3fe1cf06ada2811dU,
    0x3fe2d2b4012edc9dU, 0x3fe1c522fc1ce059U, 0x3fe2e47436e40268U, 0x3fe1bb4a4046ed29U, 0x3fe2f62a99509546U,
    0x3fe1b17c67f2bae3U, 0x3fe307d7334f10beU, 0x3fe1a7b9611a7b96U, 0x3fe3197a0fa7fe6aU, 0x3fe19e0119e0119eU,
    0x3fe32b1339121d71U, 0x3fe19453808ca29cU, 0x3fe33ca2ba328994U, 0x3fe18ab083902bdbU, 0x3fe34e289d9ce1d3U,
    0x3fe1811811811812U, 0x3fe35fa4edd36ea0U, 0x3fe1778a191bd684U, 0x3fe37117b54747b5U, 0x3fe16e0689427379U,
    0x3fe38280fe58797eU, 0x3fe1648d50fc3201U, 0x3fe393e0d3562a19U, 0x3fe15b1e5f75270dU, 0x3fe3a5373e7ebdf9U,
    0x3fe151b9a3fdd5c9U, 0x3fe3b68449fffc22U, 0x3fe1485f0e0acd3bU, 0x3fe3c7c7fff73205U, 0x3fe13f0e8d344724U,
    0x3fe3d9026a7156faU, 0x3fe135c81135c811U, 0x3fe3ea33936b2f5bU, 0x3fe12c8b89edc0acU, 0x3fe3fb5b84d16f42U,
    0x3fe12358e75d3033U, 0x3fe40c7a4880dce9U, 0x3fe11a3019a74826U, 0x3fe41d8fe84672aeU, 0x3fe1111111111111U,
    0x3fe42e9c6ddf80bfU, 0x3fe107fbbe011080U, 0x3fe43f9fe2f9ce67U, 0x3fe0fef010fef011U, 0x3fe4509a5133bb0aU,
    0x3fe0f5edfab325a2U, 0x3fe4618bc21c5ec2U, 0x3fe0ecf56be69c90U, 0x3fe472743f33aaadU, 0x3fe0e40655826011U,
    0x3fe48353d1ea88dfU, 0x3fe0db20a88f4696U, 0x3fe4942a83a2fc07U, 0x3fe0d24456359e3aU, 0x3fe4a4f85db03ebbU,
    0x3fe0c9714fbcda3bU, 0x3fe4b5bd6956e273U, 0x3fe0c0a7868b4171U, 0x3fe4c679afccee39U, 0x3fe0b7e6ec259dc8U,
    0x3fe4d72d3a39fd00U, 0x3fe0af2f722eecb5U, 0x3fe4e7d811b75bb0U, 0x3fe0a6810a6810a7U, 0x3fe4f87a3f5026e8U,
    0x3fe09ddba6af8360U, 0x3fe50913cc01686bU, 0x3fe0953f39010954U, 0x3fe519a4c0ba3446U, 0x3fe08cabb37565e2U,
    0x3fe52a2d265bc5aaU, 0x3fe0842108421084U, 0x3fe53aad05b99b7cU, 0x3fe07b9f29b8eae2U, 0x3fe54b2467999497U,
    0x3fe073260a47f7c6U, 0x3fe55b9354b40bcdU, 0x3fe06ab59c7912fbU, 0x3fe56bf9d5b3f399U, 0x3fe0624dd2f1a9fcU,
    0x3fe57c57f336f190U, 0x3fe059eea0727586U, 0x3fe58cadb5cd7989U, 0x3fe05197f7d73404U, 0x3fe59cfb25fae87dU,
    0x3fe04949cc1664c5U, 0x3fe5ad404c359f2cU, 0x3fe0410410410410U, 0x3fe5bd7d30e71c73U, 0x3fe038c6b78247fcU,
    0x3fe5cdb1dc6c1764U, 0x3fe03091b51f5e1aU, 0x3fe5ddde57149923U, 0x3fe02864fc7729e9U, 0x3fe5ee02a9241675U,
    0x3fe0204081020408U, 0x3fe5fe1edad18918U, 0x3fe0182436517a37U, 0x3fe60e32f44788d8U, 0x3fe0101010101010U,
    0x3fe62e42fefa39efU, 0x3fe0000000000000U,
});

constexpr double LARGEST_EXP_ARGUMENT = 512.0;  // OpenCV clamps beyond 2^11 and saturates its exponent field earlier

/// OpenCV's `steps >> 6` and `steps & 63` of a signed step count (negative below 1): the floor of steps / 64 and the
/// remainder 0 .. 63.
struct ExpTableSteps {
    int whole_powers{0};
    std::size_t table_place{0};
};

ExpTableSteps split_exp_steps(int steps) {
    // & on the two's complement bits, as OpenCV's & on an int; steps minus it divides by 64 exactly.
    const std::uint32_t remainder = static_cast<std::uint32_t>(steps) & EXP_TABLE_MASK;
    return {
        .whole_powers = (steps - static_cast<int>(remainder)) / EXP_TABLE_STEPS,
        .table_place = remainder,
    };
}

/// f64_exp for |argument| < LARGEST_EXP_ARGUMENT.
double opencv_exp(double argument) {
    double scaled = argument * EXP_PRESCALE;
    const ExpTableSteps steps = split_exp_steps(static_cast<int>(std::lrint(scaled)));
    const double power_of_two = double_from_fields(steps.whole_powers + DOUBLE_EXPONENT_BIAS, 0);
    scaled = (scaled - std::nearbyint(scaled)) * EXP_POSTSCALE;
    const double table_entry = double_from_bits(EXP_TABLE.at(steps.table_place));
    return power_of_two * EXP_POLYNOMIAL_SCALE * table_entry * evaluate_polynomial(EXP_POLYNOMIAL, scaled);
}

/// f64_log of a positive normal double.
double opencv_log(double value) {
    const auto bits = std::bit_cast<std::uint64_t>(value);
    const std::uint64_t table_index = (bits >> LOG_REST_BITS) & LOG_TABLE_INDEX_MASK;
    const double rest = double_from_fields(DOUBLE_EXPONENT_BIAS, bits & LOG_REST_MASK) - 1.0;
    const double log_of_table_point = double_from_bits(LOG_TABLE.at(2 * table_index));
    double scaled_rest = rest * double_from_bits(LOG_TABLE.at((2 * table_index) + 1));
    if (table_index == LOG_LAST_INDEX) {
        scaled_rest += LOG_LAST_INDEX_CORRECTION;
    }
    const double rest_squared = scaled_rest * scaled_rest;
    const auto exponent =
        static_cast<int>((bits >> DOUBLE_EXPONENT_SHIFT) & DOUBLE_EXPONENT_MASK) - DOUBLE_EXPONENT_BIAS;
    return (NATURAL_LOG_OF_TWO * static_cast<double>(exponent)) + log_of_table_point +
           (evaluate_polynomial(LOG_EVEN_POLYNOMIAL, rest_squared) * rest_squared) +
           (evaluate_polynomial(LOG_ODD_POLYNOMIAL, rest_squared) * scaled_rest);
}

}  // namespace

float opencv_cube_root(float value) {
    if (!std::isfinite(value)) {
        throw Error(std::format("opencv_cube_root: the value must be finite, got {}", value));
    }
    const auto bits = std::bit_cast<std::uint32_t>(value);
    if ((bits & FLOAT_MAGNITUDE_MASK) == 0) {
        return 0.0F;
    }
    const int exponent = static_cast<int>((bits >> FLOAT_EXPONENT_SHIFT) & FLOAT_EXPONENT_MASK) - FLOAT_EXPONENT_BIAS;
    int exponent_remainder = exponent % CUBE_ROOT_EXPONENT_STEP;
    exponent_remainder -= exponent_remainder >= 0 ? CUBE_ROOT_EXPONENT_STEP : 0;
    const int root_exponent = ((exponent - exponent_remainder) / CUBE_ROOT_EXPONENT_STEP) - 1;
    const double mantissa =
        double_from_fields(exponent_remainder + DOUBLE_EXPONENT_BIAS,
                           static_cast<std::uint64_t>(bits & FLOAT_FRACTION_MASK) << FRACTION_WIDTH_DIFFERENCE);
    const double root_mantissa =
        evaluate_polynomial(CUBE_ROOT_NUMERATOR, mantissa) / evaluate_polynomial(CUBE_ROOT_DENOMINATOR, mantissa);
    const auto root_fraction = static_cast<std::uint32_t>(
        (std::bit_cast<std::uint64_t>(root_mantissa) & DOUBLE_FRACTION_MASK) >> FRACTION_WIDTH_DIFFERENCE);
    return std::bit_cast<float>(
        pack_float_bits(bits >> FLOAT_SIGN_SHIFT, root_exponent + FLOAT_EXPONENT_BIAS, root_fraction));
}

double opencv_power(double base, double exponent) {
    if (base <= 0.0 || !std::isnormal(base)) {
        throw Error(std::format("opencv_power: the base must be a positive normal number, got {}", base));
    }
    if (!std::isfinite(exponent) || exponent == std::nearbyint(exponent)) {
        throw Error(std::format("opencv_power: the exponent must be finite and not an integer, got {}", exponent));
    }
    const double argument = exponent * opencv_log(base);
    if (std::abs(argument) >= LARGEST_EXP_ARGUMENT) {
        throw Error(std::format("opencv_power: {}^{} is outside the range of the port", base, exponent));
    }
    return opencv_exp(argument);
}

}  // namespace itb::numeric
