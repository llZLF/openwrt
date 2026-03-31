/******************************************************************************
 * PWLwkf.h 
 *
 * Copyright 2024，公安部第一研究所-通信产品研发
 *
 * 文件描述: -
 *     PWL安全芯片接口库，用于PWL-W dongle的RK3562调用PWL01安全芯片 
 *     
 * --------------------------------------------------------
 * 09 Sept. 2024,  Written by fzhang
 * --------------------------------------------------------
 ******************************************************************************/
 
 #ifndef HEADER_PWLWKF_H
 #define HEADER_PWLWKF_H
 
 #if defined(__cplusplus)
 extern "C" {
 #endif
 
 /***********工程类接�?**********/
 //查询接口库版�? int PWL_GetProjVersion(unsigned int buf_size, unsigned char * ProjVer, unsigned int* ver_size);
 
 
 /***********设备类接�?**********/
 //连接设备
 int PWL_OpenCard(unsigned char *dev_path);
 //断开设备
 int PWL_CloseCard(void);
 //查询COS版本信息
 int PWL_GetCosVersion(unsigned int buf_size, unsigned char* version);
 //重启加密模块
 int PWL_ResetSE(void);
 
 
 /***********应用类接�?**********/
 //安全设备初始�? 
 unsigned int PWL_InitSecDev(unsigned char* pInPara, unsigned int uiInPara, unsigned char* pOutPara, unsigned int* puiOutPara);
 //获取鉴权邀�? 
 unsigned int PWL_GetAPSecPara(unsigned char* pInPara, unsigned int uiInPara, unsigned char* pOutPara, unsigned int* puiOutPara);
 //处理鉴权邀�? 
 unsigned int PWL_ParseAPSecPara(unsigned char* pInPara, unsigned int uiInPara, unsigned char* pOutPara, unsigned int* puiOutPara);
 //获取鉴权请求
 unsigned int PWL_GetSTAAuthReq(unsigned char* pInPara, unsigned int uiInPara, unsigned char* pOutPara, unsigned int* puiOutPara);
 //获取鉴权响应（非OCS模式�? unsigned int PWL_GetAPAuthRes(unsigned char* pInPara, unsigned int uiInPara, unsigned char* pOutPara, unsigned int* puiOutPara);
 //获取OCS请求
 unsigned int PWL_GetAPOCSReq(unsigned char* pInPara, unsigned int uiInPara, unsigned char* pOutPara, unsigned int* puiOutPara);
 //获取鉴权响应（OCS模式�? unsigned int PWL_GetAPAuthResWithOCS(unsigned char* pInPara, unsigned int uiInPara, unsigned char* pOutPara, unsigned int* puiOutPara);
 //获取鉴权确认
 unsigned int PWL_GetSTAAuthConf(unsigned char* pInPara, unsigned int uiInPara, unsigned char* pOutPara, unsigned int* puiOutPara);
 //清除AP中的STA信息
 unsigned int PWL_ClearSTAInAP(unsigned char* pInPara, unsigned int uiInPara, unsigned char* pOutPara, unsigned int* puiOutPara);
 //获取AP中的STA信息
 unsigned int PWL_ListSTAInAP(unsigned char* pInPara, unsigned int uiInPara, unsigned char* pOutPara, unsigned int* puiOutPara);
 
 #if defined(__cplusplus)
 }
 #endif
 
 #endif      
 
