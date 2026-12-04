/**
  ******************************************************************************
  * @file    network_data_params.c
  * @author  AST Embedded Analytics Research Platform
  * @date    2026-12-04T04:38:32+0100
  * @brief   AI Tool Automatic Code Generator for Embedded NN computing
  ******************************************************************************
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  ******************************************************************************
  */

#include "network_data_params.h"


/**  Activations Section  ****************************************************/
ai_handle g_network_activations_table[1 + 2] = {
  AI_HANDLE_PTR(AI_MAGIC_MARKER),
  AI_HANDLE_PTR(NULL),
  AI_HANDLE_PTR(AI_MAGIC_MARKER),
};




/**  Weights Section  ********************************************************/
AI_ALIGNED(32)
const ai_u64 s_network_weights_array_u64[155] = {
  0xbe9ab99f3e8d809eU, 0x3e5399c3bed0b771U, 0x3e2a6673be2d210eU, 0x3e0eb7acbd8716ddU,
  0xbeb35bbebcacbfa0U, 0x3e117634be80e519U, 0x3e0cd554be1a71e8U, 0x3f848edbbda81734U,
  0xbf0303f33f07bd30U, 0xbee61cef3e9e20d1U, 0x3f9f5366beaa38a8U, 0x3e84b450be3681b4U,
  0x3f0a2977bc8372aaU, 0x3d604b933f5cae91U, 0xbd00b1863e9244a8U, 0x3ed16c6cbed73931U,
  0xbf0b7be8be4ac362U, 0x3e9faa62be6a0bb9U, 0xbd9970683e30cdbeU, 0x3bd9842b3f258bdfU,
  0xbeaad37d3f9c03d6U, 0x3f020fb7bfbf5df6U, 0x3f41bc9b3f597a24U, 0x3f2703f33f3eef9cU,
  0x3f0471e3406ab77cU, 0xbe99c6fc3f32a932U, 0xbeecbc4d3e04728eU, 0xc0b070b53e919aa7U,
  0xbed89b32bea09a4eU, 0x3da7f6103ddf06c0U, 0xbedf2f81bf001975U, 0x3e668709be84f701U,
  0x3d9f29553e138136U, 0x3e37202bbed48a64U, 0x3eba279ebf83652dU, 0xbe3ac2da3940490aU,
  0x3eef8a6e3e977eb7U, 0xbdc0eecbbe8ddb47U, 0x3fd5352f401d0523U, 0x3e5123d3bf5dfcfbU,
  0x3e14f2113d89eb86U, 0xbf0173223e22cf63U, 0xbe4438bd3f17258cU, 0x3f502d1fbde72d22U,
  0x3eb7b709bced52e7U, 0x400744543f34ef96U, 0x3d86cd89beda1d38U, 0xbe10d4bdbd2ee7ffU,
  0xbfcc9a03be1cda3cU, 0x3e944a2bbd257b4bU, 0x3dffa619beede27dU, 0x3d6b6819beeef6e0U,
  0xbed824acbe314754U, 0xbeefa9d6bd1ba9a8U, 0x3eb7e2a8beafa553U, 0xbefbb7863ef2f2b2U,
  0xbd3cff57U, 0xbe970fa63e7b6361U, 0xbe96c9d6bdae1fbfU, 0xbf2351743eb6e7cdU,
  0x3f3409af00000000U, 0x3d1e86943e3e527cU, 0xbedb4c16bec5222fU, 0xbc8b22a0U,
  0x3e9b15083efdc4c4U, 0xbe6ad5683e1db0a0U, 0xbeb490943bfd2a00U, 0xbdefa4c0be4523b8U,
  0x3e1190683e89bef0U, 0xbe962348bce8cb40U, 0xbe45e1983e2c82f0U, 0x3e1a3960be7f1b50U,
  0xbee1c294beb3d502U, 0xbd9ab331be93f38aU, 0xbeda8cb53d86eb77U, 0xbfc2435b3ebd6894U,
  0x3fa41b693e73c520U, 0x3f25fabe3f1a9530U, 0xbfe671183d4ae9c8U, 0xbe4c8640bef05be4U,
  0x3e4d9c083ea68e34U, 0xbd5df120bdc82370U, 0xbe8706c43eddc50cU, 0xbeb35364bdccfc60U,
  0xbd8b18a0be746908U, 0x3eb1b6dcbed6747cU, 0x3e5872f0bead52a0U, 0xbe2ba0b8be8eea70U,
  0x3e5f5ab0bee780fcU, 0xbe6392d83f1c9fffU, 0x3eaf5768bd91b242U, 0xbe32432a3f8b59a9U,
  0xbef9bbfc3db10c70U, 0xbfc0ed45bd0f72adU, 0xc01d30dabe8ed1e9U, 0x3e7c01e83e36a9f5U,
  0xbe3178683e444b10U, 0xbd6e39acbdd07950U, 0xbedd6f953e3d4ac8U, 0xbe5d34d83c582cb4U,
  0xbed803933ee2aa08U, 0xbe987936386486faU, 0xbecd5337bbc364f4U, 0xbececc2c3d698f40U,
  0x3e4dbf78bebd4164U, 0x3f98ec2d3ef445e7U, 0x3f963a513e580154U, 0x3e260a483f019c7dU,
  0xbf1c7e02bcb31bc0U, 0x3f8005ef3ecc8435U, 0x404d62373f00f9eeU, 0xbed41adc3e0bac84U,
  0xbdd8fb20be72f0a0U, 0xbd0e02203cd03a00U, 0x3adc1400becfd3fcU, 0xbec1f954beecd25cU,
  0xbe9fad10be8331dcU, 0xbeb787243d30e3e0U, 0x3dd255f0be6e9bb0U, 0xbe6031b8be5ce928U,
  0xbe14a4c0bed7f154U, 0x3e2958a3bf8654e3U, 0x3ef58d623ea00d7bU, 0xbee15d3c3ec6dd01U,
  0xc0248692bed71134U, 0x3b4865b83efdf1eaU, 0x3fe20a863f0a2e68U, 0x3e19b698bdde76a6U,
  0x3f2e595e00000000U, 0x3e5631ad00000000U, 0x3dffb547bda70de4U, 0xbd3204c100000000U,
  0x3db989c43ef1d100U, 0xbed00f82bdb87298U, 0x3f296e043c98c513U, 0x3f83d95abeba7c62U,
  0xc08b98b3bea8536aU, 0x3fbf5ffc3f195030U, 0x3f28de0f3dff86d0U, 0xbdea27c8be9b9be4U,
  0x3e4a6b2abdceb608U, 0xbf8c2bb4bf26e6aeU, 0x3f5de764bf065197U, 0xbfb8055a3ed85910U,
  0x3ff0334f3e0cb11cU, 0x4007ec62bf1e3003U, 0xbf930ae53f046220U, 0xbf75c6633f0bbb1aU,
  0x3f6517a83f217124U, 0xc071b5e43ddbc250U, 0x3f295b953d243729U, 0xbf11bfc93eccaf08U,
  0xbf0fa8693cfbddc5U, 0x3eb50b083eb138b8U, 0xbe9d63abU,
};


ai_handle g_network_weights_table[1 + 2] = {
  AI_HANDLE_PTR(AI_MAGIC_MARKER),
  AI_HANDLE_PTR(s_network_weights_array_u64),
  AI_HANDLE_PTR(AI_MAGIC_MARKER),
};

