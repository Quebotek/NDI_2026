/* Driver I2C de la HAL, inclus par balise.c.
 * STM32CubeIDE peut oublier de compiler stm32n6xx_hal_i2c*.c (liens de .project
 * non relus). Les fonctions sont "weak" : si l'IDE compile aussi les vrais
 * fichiers, ce sont eux qui sont utilises, sans symbole en double. */
#ifndef HAL_I2C_INCLUS_H
#define HAL_I2C_INCLUS_H

#pragma weak HAL_I2C_DeInit
#pragma weak HAL_I2C_DisableListen_IT
#pragma weak HAL_I2C_ER_IRQHandler
#pragma weak HAL_I2C_EV_IRQHandler
#pragma weak HAL_I2C_EnableListen_IT
#pragma weak HAL_I2C_GetError
#pragma weak HAL_I2C_GetMode
#pragma weak HAL_I2C_GetState
#pragma weak HAL_I2C_Init
#pragma weak HAL_I2C_IsDeviceReady
#pragma weak HAL_I2C_Master_Abort_IT
#pragma weak HAL_I2C_Master_Receive
#pragma weak HAL_I2C_Master_Receive_DMA
#pragma weak HAL_I2C_Master_Receive_IT
#pragma weak HAL_I2C_Master_Seq_Receive_DMA
#pragma weak HAL_I2C_Master_Seq_Receive_IT
#pragma weak HAL_I2C_Master_Seq_Transmit_DMA
#pragma weak HAL_I2C_Master_Seq_Transmit_IT
#pragma weak HAL_I2C_Master_Transmit
#pragma weak HAL_I2C_Master_Transmit_DMA
#pragma weak HAL_I2C_Master_Transmit_IT
#pragma weak HAL_I2C_Mem_Read
#pragma weak HAL_I2C_Mem_Read_DMA
#pragma weak HAL_I2C_Mem_Read_IT
#pragma weak HAL_I2C_Mem_Write
#pragma weak HAL_I2C_Mem_Write_DMA
#pragma weak HAL_I2C_Mem_Write_IT
#pragma weak HAL_I2C_Slave_Receive
#pragma weak HAL_I2C_Slave_Receive_DMA
#pragma weak HAL_I2C_Slave_Receive_IT
#pragma weak HAL_I2C_Slave_Seq_Receive_DMA
#pragma weak HAL_I2C_Slave_Seq_Receive_IT
#pragma weak HAL_I2C_Slave_Seq_Transmit_DMA
#pragma weak HAL_I2C_Slave_Seq_Transmit_IT
#pragma weak HAL_I2C_Slave_Transmit
#pragma weak HAL_I2C_Slave_Transmit_DMA
#pragma weak HAL_I2C_Slave_Transmit_IT
#pragma weak HAL_I2CEx_ConfigAnalogFilter
#pragma weak HAL_I2CEx_ConfigDigitalFilter
#pragma weak HAL_I2CEx_ConfigFastModePlus
#pragma weak HAL_I2CEx_DisableWakeUp
#pragma weak HAL_I2CEx_EnableWakeUp

#include "../../../Drivers/STM32N6xx_HAL_Driver/Src/stm32n6xx_hal_i2c.c"
#include "../../../Drivers/STM32N6xx_HAL_Driver/Src/stm32n6xx_hal_i2c_ex.c"

#endif
