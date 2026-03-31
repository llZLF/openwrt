#include<stdio.h>
#include "pwlwkf.h"

#include <stdint.h> // For uint32_t
#include <string.h> // For memcpy
#include <time.h>
#include <arpa/inet.h>
#define MAC_ADDRESS_LEN 6
#define NUM_MyEncryption 1
#define MAX_BUFFER_SIZE 128  // 最大缓冲区大小
#define MAX_RETURN_SIZE 512
#define MAX_STA_SIZE 1024
#define MAX_APRes_SIZE 2048
unsigned char T;
unsigned char L;

uint64_t htonll(uint64_t val) {
    // 如果系统已经是大端序，直接返回（通常PC和路由器是小端序，这一步会被编译器优化掉）
    if (htonl(1) == 1) return val;
    
    // 将64位拆分成两个32位，分别转换后交换位置
    return (((uint64_t)htonl(val)) << 32) | htonl(val >> 32);
}

uint64_t get_milliseconds_timestamp(void) {
    struct timespec ts;
    uint64_t timestamp_ms = 0;

    if (clock_gettime(CLOCK_REALTIME, &ts) == 0) {
        timestamp_ms = (uint64_t)ts.tv_sec * 1000ULL + ts.tv_nsec / 1000000ULL;
    } else {
        timestamp_ms = 0;
    }
    return timestamp_ms;
}

int initializeDeviceBuffer(
    char *buffer,
    size_t buffer_size,
    unsigned char deviceID,   // 设备ID
    unsigned char deviceType,    // 设备类型
    uint32_t deviceCapability, // 使用 uint32_t 确保4字节
    unsigned char *rokeyID,       // 设备ROKEY标识
    const unsigned char *encryptionSuites,     // 加密算法套件
    const unsigned char *macAddress     // MAC地址
){
    if (buffer == NULL || buffer_size == 0) {
        fprintf(stderr, "Error: Buffer is NULL or buffer_size is 0.\n");
        return -1;
    }
    if (macAddress == NULL) {
        fprintf(stderr, "Error: macAddress is NULL.\n");
        return -1;
    }

    char *ptr = buffer;
    size_t bytes_written = 0;

    // 1. �豸��� (1�ֽ�)
    if (bytes_written + 1 > buffer_size) return -1;
    T = 0;
    *ptr++ = T;
    *ptr++ = deviceID;
    bytes_written += 2;

    // 2. 设备类型 (1字节)
    if (bytes_written + 1 > buffer_size) return -1;
    T = 1;
    *ptr++ = T;
    *ptr++ = deviceType;
    bytes_written += 2;

  // 3. 设备能力 (4字节)
    // 注意：这里直接使用 uint32_t，字节序取决于当前系统的字节序
    // 如果需要跨平台传输，那么需要手动进行字节序转换（例如，转换为大端序）
    if (bytes_written + sizeof(uint32_t) > buffer_size) return -1;
    T = 10;
    *ptr++ = T;
    // memcpy(ptr, &deviceCapability, sizeof(uint32_t));
    // ptr += sizeof(uint32_t);
    uint32_t cap_net = htonl(deviceCapability); 
    memcpy(ptr, &cap_net, sizeof(uint32_t));
    ptr += sizeof(uint32_t);
    bytes_written += sizeof(uint32_t)+1;
    // 4. 设备ROKEY标识 (1字节)
    // 假设"一个字节的数组"意味着一个单字节的值
    if (bytes_written + 1 > buffer_size) return -1;
    T = 67;
    *ptr++ = T;
    L = 6;
    *ptr++ = L;
    memcpy(ptr, rokeyID, 6);
    ptr += 6;
    bytes_written += 8;
  // 5. 指示设备所支持的加密算法套件
    // 先写套件数量 (1字节)，然后写入每个套件 (每个1字节)
    if (bytes_written + NUM_MyEncryption > buffer_size) return -1;
    T = 64;
    *ptr++ = T;
    L = 1;
    *ptr++ = L;
    memcpy(ptr, encryptionSuites, NUM_MyEncryption);
    ptr += NUM_MyEncryption;
    bytes_written += NUM_MyEncryption+2;

    // 6. �豸������MAC��ַ (6�ֽ�)
    if (bytes_written + MAC_ADDRESS_LEN > buffer_size) return -1;
        T = 65;
    *ptr++ = T;
    L = 6 ;
    *ptr++ = L;
    memcpy(ptr, macAddress, MAC_ADDRESS_LEN);
    ptr += MAC_ADDRESS_LEN;
    bytes_written += MAC_ADDRESS_LEN+2;
    
    return (int)bytes_written;
}


int SecParaBuffer(
    unsigned char *buffer,
    size_t buffer_size,
    unsigned char deviceID,
    uint16_t beaconPeriod,      // 2字节
    uint64_t securityParamTime  // 8字节
) {
    if (buffer == NULL || buffer_size == 0) {
        fprintf(stderr, "Error: Buffer is NULL or buffer_size is 0.\n");
        return -1;
    }

  // 计算所需的总大小
    // 1 (deviceID) + 2 (beaconPeriod) + 8 (securityParamTime) = 11 字节
    const size_t required_size = 1 + sizeof(uint16_t) + sizeof(uint64_t);

    if (buffer_size < required_size) {
        fprintf(stderr, "Error: Buffer size (%zu) is too small. Required: %zu bytes.\n", buffer_size, required_size);
        return -1;
    }

    unsigned char *ptr = buffer;
    size_t bytes_written = 0;

    // 1. 设备ID (1字节)
    T = 0;
    *ptr++ = T;
    *ptr++ = deviceID;
    bytes_written += 2;
    // 2. Beacon的广播周期 (2字节)
    // 注意：这里直接使用 uint16_t，字节序取决于当前系统的字节序
    // 如果需要跨平台传输，那么需要手动进行字节序转换（例如，转换为大端序）
    T = 5;
    *ptr++ = T;
    memcpy(ptr, &beaconPeriod, sizeof(uint16_t));
    // uint16_t beacon_net = htons(beaconPeriod); // Host to Network Short
    // memcpy(ptr, &beacon_net, sizeof(uint16_t));
    ptr += sizeof(uint16_t);
    bytes_written += sizeof(uint16_t)+1;

    // 3. 获取设备的安全参数时间 (8字节)
    // 注意：这里直接使用 uint64_t，字节序取决于当前系统的字节序
        T = 14;
    *ptr++ = T;
    memcpy(ptr, &securityParamTime, sizeof(uint64_t));
    // uint64_t time_net = htonll(securityParamTime); // Host to Network Long Long
    // memcpy(ptr, &time_net, sizeof(uint64_t));
    ptr += sizeof(uint64_t);
    bytes_written += sizeof(uint64_t)+1;

    return (int)bytes_written;
}

int GetStaAuData(
    unsigned char *buffer,
    size_t buffer_size,
    unsigned char  DevNo,
    uint64_t securityParamTime ,
    unsigned char InvaPKM,
    uint32_t  Capability,
    unsigned char *CipherSL,
    unsigned char *AKMList,
    unsigned char *ROKHID,
    unsigned char *BPN,
    unsigned char *AAD
){
    if (buffer == NULL || buffer_size == 0) {
        fprintf(stderr, "Error: Buffer is NULL or buffer_size is 0.\n");
        return -1;
    }

  // 计算所需的总大小
    // 1 (deviceID) + 2 (beaconPeriod) + 8 (securityParamTime) = 11 字节
    // const size_t required_size = 1 + sizeof(uint16_t) + sizeof(uint64_t);

    // if (buffer_size < required_size) {
    //     fprintf(stderr, "Error: Buffer size (%zu) is too small. Required: %zu bytes.\n", buffer_size, required_size);
    //     return -1;
    // }

    unsigned char *ptr = buffer;
    size_t bytes_written = 0;

    // 1. 设备ID (1字节)
    T = 0;
    *ptr++ = T;
    *ptr++ = DevNo;
    bytes_written += 2;
    // 2. Beacon的广播周期 (2字节)
    // 注意：这里直接使用 uint16_t，字节序取决于当前系统的字节序
    // 如果需要跨平台传输，那么需要手动进行字节序转换（例如，转换为大端序）
    T = 13;
    *ptr++ = T;
    memcpy(ptr, &securityParamTime, sizeof(uint64_t));
    // uint16_t beacon_net = htons(beaconPeriod); // Host to Network Short
    // memcpy(ptr, &beacon_net, sizeof(uint16_t));
    ptr += sizeof(uint64_t);
    bytes_written += sizeof(uint64_t)+1;

    // 3. 获取设备的安全参数时间 (8字节)
    // 注意：这里直接使用 uint64_t，字节序取决于当前系统的字节序
        T = 2;
    *ptr++ = T;
    *ptr++= InvaPKM;
    bytes_written += 2;

    T = 11;
    *ptr++ = T;
    memcpy(ptr, &Capability, sizeof(uint32_t));
    // uint16_t beacon_net = htons(beaconPeriod); // Host to Network Short
    // memcpy(ptr, &beacon_net, sizeof(uint16_t));
    ptr += sizeof(uint32_t);
    bytes_written += sizeof(uint32_t)+1;

  // 5. 指示设备所支持的加密算法套件
    // 先写套件数量 (1字节)，然后写入每个套件 (每个1字节)
    T = 64;
    *ptr++ = T;
    L = 1;
    *ptr++ = L;
    memcpy(ptr, CipherSL, NUM_MyEncryption);
    ptr += NUM_MyEncryption;
    bytes_written += NUM_MyEncryption+2;

    //AKM
        T = 65;
    *ptr++ = T;
    L = 1;
    *ptr++ = L;
    memcpy(ptr, AKMList, NUM_MyEncryption);
    ptr += NUM_MyEncryption;
    bytes_written += NUM_MyEncryption+2;

    T = 66;
    *ptr++ = T;
    L = 6;
    *ptr++ = L;
    memcpy(ptr, ROKHID, 6);
    ptr += 6;
    bytes_written += 8;

   T = 67;
    *ptr++ = T;
    L = 16;
    *ptr++ = L;
    memcpy(ptr, BPN, 16);
    ptr += 16;
    bytes_written += 18;

   T = 68;
    *ptr++ = T;
    L = 8;
    *ptr++ = L;
    memcpy(ptr, AAD, 8);
    ptr += 8;
    bytes_written += 10;
    return (int)bytes_written;

}

int GetAPAuData(
    unsigned char *buffer,
    size_t buffer_size,
    unsigned char  DevNo,
    uint64_t securityParamTime ,
    unsigned char SeCipSu,      //Sta选择的加密算法套件
    unsigned char SeAKM,
    uint16_t  SeAA,
    unsigned char *STAMAC,
    unsigned char *AuthReq,
    size_t AuthReq_len,
    unsigned char *StaPMK,
    size_t StaPMK_len,
    unsigned char *GPN,
    unsigned char *AAD,
    size_t AAD_len
){
    if (buffer == NULL || buffer_size == 0) {
        fprintf(stderr, "Error: Buffer is NULL or buffer_size is 0.\n");
        return -1;
    }

  // 计算所需的总大小
    // 1 (deviceID) + 2 (beaconPeriod) + 8 (securityParamTime) = 11 字节
    // const size_t required_size = 1 + sizeof(uint16_t) + sizeof(uint64_t);

    // if (buffer_size < required_size) {
    //     fprintf(stderr, "Error: Buffer size (%zu) is too small. Required: %zu bytes.\n", buffer_size, required_size);
    //     return -1;
    // }

    unsigned char *ptr = buffer;
    size_t bytes_written = 0;

    // 1. 设备ID (1字节)
    T = 0;
    *ptr++ = T;
    *ptr++ = DevNo;
    bytes_written += 2;
    // 2. Beacon的广播周期 (2字节)
    // 注意：这里直接使用 uint16_t，字节序取决于当前系统的字节序
    // 如果需要跨平台传输，那么需要手动进行字节序转换（例如，转换为大端序）
    T = 13;
    *ptr++ = T;
    memcpy(ptr, &securityParamTime, sizeof(uint64_t));
    // uint16_t beacon_net = htons(beaconPeriod); // Host to Network Short
    // memcpy(ptr, &beacon_net, sizeof(uint16_t));
    ptr += sizeof(uint64_t);
    bytes_written += sizeof(uint64_t)+1;

    // 3. 获取设备的安全参数时间 (8字节)
    // 注意：这里直接使用 uint64_t，字节序取决于当前系统的字节序
        T = 2;
    *ptr++ = T;
    *ptr++= SeCipSu;
    bytes_written += 2;

    T = 3;
    *ptr++ = T;
    *ptr++= SeAKM;
    bytes_written += 2;

    T = 4;
    *ptr++ = T;
    memcpy(ptr, &SeAA, sizeof(uint16_t));
    // uint16_t beacon_net = htons(beaconPeriod); // Host to Network Short
    // memcpy(ptr, &beacon_net, sizeof(uint16_t));
    ptr += sizeof(uint16_t);
    bytes_written += sizeof(uint16_t)+1;


        T = 65;
    *ptr++ = T;
    L = MAC_ADDRESS_LEN;
    *ptr++ = L;
    memcpy(ptr, STAMAC, MAC_ADDRESS_LEN);
    ptr += MAC_ADDRESS_LEN;
    bytes_written += MAC_ADDRESS_LEN+2;

    T = 66;
    *ptr++ = T;
    L =AuthReq_len ;
    *ptr++ = L;
    memcpy(ptr, AuthReq, L);
    ptr += L;
    bytes_written +=L+2;

   T = 67;
    *ptr++ = T;
    L =StaPMK_len;
    *ptr++ = L;
    memcpy(ptr, StaPMK, L);
    ptr += L;
    bytes_written += L+2;

   T = 64;
    *ptr++ = T;
    L = 16;
    *ptr++ = L;
    memcpy(ptr, GPN, 16);
    ptr += 16;
    bytes_written += 18;

    T = 65;
    *ptr++ = T;
    L = AAD_len;
    *ptr++ = L;
    memcpy(ptr, AAD, L);
    ptr += L;
    bytes_written += L+2;
    return (int)bytes_written;

}

int GetSTAAuConfData(
  unsigned char *buffer,
    size_t buffer_size,
    unsigned char  DevNo,
    uint64_t securityParamTime ,
    unsigned char *AuthRes,      
    size_t AuthRes_len,
    unsigned char *BNotify,
    size_t BNotify_len
){


        if (buffer == NULL || buffer_size == 0) {
        fprintf(stderr, "Error: Buffer is NULL or buffer_size is 0.\n");
        return -1;
    }

  // 计算所需的总大小
    // 1 (deviceID) + 2 (beaconPeriod) + 8 (securityParamTime) = 11 字节
    // const size_t required_size = 1 + sizeof(uint16_t) + sizeof(uint64_t);

    // if (buffer_size < required_size) {
    //     fprintf(stderr, "Error: Buffer size (%zu) is too small. Required: %zu bytes.\n", buffer_size, required_size);
    //     return -1;
    // }

    unsigned char *ptr = buffer;
    size_t bytes_written = 0;
 // 1. 设备ID (1字节)
    T = 0;
    *ptr++ = T;
    *ptr++ = DevNo;
    bytes_written += 2;
    // 2. Beacon的广播周期 (2字节)
    // 注意：这里直接使用 uint16_t，字节序取决于当前系统的字节序
    // 如果需要跨平台传输，那么需要手动进行字节序转换（例如，转换为大端序）
    T = 13;
    *ptr++ = T;
    memcpy(ptr, &securityParamTime, sizeof(uint64_t));
    // uint16_t beacon_net = htons(beaconPeriod); // Host to Network Short
    // memcpy(ptr, &beacon_net, sizeof(uint16_t));
    ptr += sizeof(uint64_t);
    bytes_written += sizeof(uint64_t)+1;

      T = 66;
    *ptr++ = T;
    L = AuthRes_len;
    *ptr++ = L;
    memcpy(ptr, AuthRes, L);
    ptr += L;
    bytes_written += L+2;

    T = 67;
    *ptr++ = T;
    L = BNotify_len;
    *ptr++ = L;
    memcpy(ptr, BNotify, L);
    ptr += L;
    bytes_written += L+2;
    return (int)bytes_written;
}



int main(){
    //�豸��ʼ��������ֵ
    unsigned char myDeviceID = 0;
    unsigned char myDeviceType = 0;
    uint32_t myDeviceCapability = 0x0; 
    unsigned char myRokeyID[] ={0x02,0x34,0x18,0x64,0x00,0x13};
    unsigned char myEncryptionSuites[] = {0x01};
    unsigned char myMacAddress[] = {0x34, 0x68, 0x59, 0x78, 0x34,0x45};
    unsigned char StaMacAddress[] = {0x00, 0x68, 0x59, 0x78, 0x88,0x88};
    unsigned char  InvaPMK = 0;
    uint16_t AAN = 0;
    unsigned char StaPMK[] = {0x01,0x02};
    size_t StaPMK_len  = sizeof(StaPMK)/sizeof(StaPMK[0]);
    unsigned char AKM[] = {0x01};
    unsigned char BPN[] = {0x00,0x00,0x00,0x90,0x02,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00};
    unsigned char GPN[]  ={0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x01};
    unsigned char AAD[] = {0x23,0x34,0x41,0x51,0x89,0x24,0x19,0x12};
    size_t Add_len  = sizeof(AAD)/sizeof(AAD[0]);
    unsigned char AuthReq[] = {0x01,0x00,0x5A,0x5A,0x5A,0x5A,0x5A,0x5A,0x5A,0x5A,0x5A,0x5A,0x5A,0x5A,0x5A,0x5A,0x5A,0x5A};
    size_t AuthReq_len  = sizeof(AuthReq)/sizeof(AuthReq[0]);
   unsigned char AuthRes[] = {0x01,0x00,0x5A,0x5A,0x5A,0x5A,0x5A,0x5A,0x5A,0x5A,0x5A,0x5A,0x5A,0x5A,0x5A};
    size_t AuthRes_len  = sizeof(AuthRes)/sizeof(AuthRes[0]);
    unsigned char BNotify[] = {0x01,0x00,0x88,0x88,0x88,0x88,0x88,0x88,0x88,0x88,0x88,0x88,0x88,0x88,0x88,0x88,0x88,0x88,0x6A,0x04};
    size_t BNotify_len  = sizeof(BNotify)/sizeof(BNotify[0]);

    
    // 预留一个足够大的缓冲区
    // 1 (ID) + 1 (Type) + 4 (Capability) + 1 (ROKEY) +  + 2 (Suites) + 6 (MAC)
    // 最小大小 (N=0): 1+1+4+1+2+6 = 15 字节
    
    // 获取安全参数初始值
    uint16_t myBeaconPeriod = 200; 
    uint64_t mySecurityParamTime = get_milliseconds_timestamp();
    printf("Timestamp (Decimal): %llu\n", (unsigned long long)mySecurityParamTime);
    // 设备初始化缓冲区指针
    char deviceBuffer[MAX_BUFFER_SIZE];
    memset(deviceBuffer, 0, MAX_BUFFER_SIZE); 
    
     // 获取安全参数缓冲区指针
     char pInParaAP[MAX_BUFFER_SIZE];
     memset(pInParaAP, 0, MAX_BUFFER_SIZE);


    // 获取鉴权请求
     char AuthReqSta[MAX_BUFFER_SIZE];
     memset(AuthReqSta, 0, MAX_BUFFER_SIZE);

     //获取鉴权响应
     char AuthResAp[MAX_RETURN_SIZE];
     memset(AuthResAp, 0, MAX_RETURN_SIZE);

     //获取鉴权确认
     char AuthConfSta[MAX_RETURN_SIZE];
     memset(AuthConfSta, 0, MAX_RETURN_SIZE);

     
      // 调用函数设置设备初始化缓冲区
     int actual_size = initializeDeviceBuffer(
        deviceBuffer,
        MAX_BUFFER_SIZE,
        myDeviceID,
        myDeviceType,
        myDeviceCapability,
        myRokeyID,
        myEncryptionSuites,
        myMacAddress
    );
    
    // 调用函数获取安全参数缓冲区
    int actual_size1 = SecParaBuffer(
        pInParaAP,
        MAX_BUFFER_SIZE,
        myDeviceID,
        myBeaconPeriod,
        mySecurityParamTime
    );
// 调用函数获取鉴权请求缓冲区
    int actual_size2 = GetStaAuData(
        AuthReqSta,
        MAX_BUFFER_SIZE,
        myDeviceID,
        mySecurityParamTime,
        InvaPMK,
        myDeviceCapability,
        myEncryptionSuites,
        AKM,
        myRokeyID,
        BPN,
        AAD
    );


    // 调用函数获取鉴权请求缓冲区
    int actual_size3 = GetAPAuData(
        AuthResAp,
        MAX_RETURN_SIZE,
        myDeviceID,
        mySecurityParamTime,
        myEncryptionSuites[0],
        AKM[0],
        AAN,
        StaMacAddress,
        AuthReq,
        AuthReq_len,
        StaPMK,
        StaPMK_len,
        GPN,
        AAD,
        Add_len
    );

 // 调用函数获取鉴权确认缓冲区
    int actual_size4 = GetSTAAuConfData(
        AuthConfSta,
        MAX_RETURN_SIZE,
        myDeviceID,
        mySecurityParamTime,
        AuthRes,
        AuthRes_len,
        BNotify,
        BNotify_len
    );

    
     // 设备初始化缓冲区打印
     if (actual_size != -1) {
        printf("设备初始化缓冲区已写入的字节数: %d\n", actual_size);
        printf("缓冲区内容 (十六进制): ");
        for (int i = 0; i < actual_size; i++) {
            printf("%02X ", (unsigned char)deviceBuffer[i]);
        }
        printf("\n");
        printf("缓冲区内容 (十进制): ");
        for (int i = 0; i < actual_size; i++) {
            printf("%d ", (unsigned char)deviceBuffer[i]);
        }
        printf("\n");
        }
     //  获取安全参数缓冲区打印
         if (actual_size1 != -1) {
            printf("设备初始化缓冲区已写入的字节数: %d\n", actual_size1);
            printf("缓冲区内容 (十六进制): ");
        for (int i = 0; i < actual_size1; i++) {

            printf("%02X ", pInParaAP[i]);
        }
        printf("\n");
        printf("缓冲区内容 (十进制): ");
        for (int i = 0; i < actual_size1; i++) {
            printf("%d ", (unsigned char)pInParaAP[i]);
        }
        printf("\n");
        }
// 获取鉴权请求缓冲区输入数据打印
        if (actual_size2 != -1) {
            printf("设备初始化缓冲区已写入的字节数: %d\n", actual_size2);
            printf("缓冲区内容 (十六进制): ");
        for (int i = 0; i < actual_size2; i++) {

            printf("%02X ", AuthReqSta[i]);
        }
        printf("\n");
        printf("缓冲区内容 (十进制): ");
        for (int i = 0; i < actual_size2; i++) {
            printf("%d ", (unsigned char)AuthReqSta[i]);
        }
        printf("\n");
        }

// 获取鉴权响应缓冲区输入数据打印
        if (actual_size3 != -1) {
            printf("设备初始化缓冲区已写入的字节数: %d\n", actual_size3);
            printf("缓冲区内容 (十六进制): ");
        for (int i = 0; i < actual_size3; i++) {

            printf("%02X ", AuthResAp[i]);
        }
        printf("\n");
        printf("缓冲区内容 (十进制): ");
        for (int i = 0; i < actual_size3; i++) {
            printf("%d ", (unsigned char)AuthResAp[i]);
        }
        printf("\n");
        }

// 获取鉴权确认缓冲区输入数据打印
        if (actual_size4 != -1) {
            printf("设备初始化缓冲区已写入的字节数: %d\n", actual_size4);
            printf("缓冲区内容 (十六进制): ");
        for (int i = 0; i < actual_size4; i++) {

            printf("%02X ", AuthConfSta[i]);
        }
        printf("\n");
        printf("缓冲区内容 (十进制): ");
        for (int i = 0; i < actual_size4; i++) {
            printf("%d ", (unsigned char)AuthConfSta[i]);
        }
        printf("\n");
        }

    unsigned char pOutPara[MAX_BUFFER_SIZE];    
    uint32_t puiOutPara[1];  // 只需要一个uint32_t值，用于输入/输出长度
    puiOutPara[0] = MAX_BUFFER_SIZE;  // 输入时：设置输出缓冲区大小
    unsigned char pOutPara1[MAX_RETURN_SIZE];
    uint32_t puiOutPara1[1];  // 只需要一个uint32_t值，用于输入/输出长度
    puiOutPara1[0] = MAX_RETURN_SIZE;  // 输入时：设置输出缓冲区大小
    unsigned int buffer_size = 4*512;
	  unsigned char data_out[buffer_size];

    //获取鉴权请求输出参数
 unsigned char pOutPara2[MAX_STA_SIZE];    
    uint32_t puiOutPara2[1];  // 只需要一个uint32_t值，用于输入/输出长度
     puiOutPara2[0] = MAX_STA_SIZE;  // 输入时：设置输出缓冲区大小

//获取鉴权响应输出参数
 unsigned char pOutPara3[MAX_APRes_SIZE];    
    uint32_t puiOutPara3[1];  // 只需要一个uint32_t值，用于输入/输出长度
     puiOutPara3[0] = MAX_APRes_SIZE;  // 输入时：设置输出缓冲区大小
//获取鉴权确认输出参数
 unsigned char pOutPara4[MAX_APRes_SIZE];    
    uint32_t puiOutPara4[1];  // 只需要一个uint32_t值，用于输入/输出长度
     puiOutPara4[0] = MAX_APRes_SIZE;  // 输入时：设置输出缓冲区大小

   	unsigned char *dev_path = "/dev/sg0";
       int s = PWL_OpenCard(dev_path);
    printf("Device started successfully:%d\n",s);
    // 打印版本信息
  	PWL_GetCosVersion(buffer_size,data_out);
	  printf("CosVersion:%s\n",data_out);
     // 设备初始化返回参数
    PWL_InitSecDev(deviceBuffer,actual_size,pOutPara,puiOutPara); 

    printf("data length : %d\n",puiOutPara[0]);
    // printf("MAC address:%02X\n",pOutPara);
    printf("MAC address:");
    for (int i = 0; i < puiOutPara[0]; i++) {
        printf("%02X ", pOutPara[i]);
    }

    // 打印获取安全参数返回参数
    PWL_GetAPSecPara(pInParaAP,actual_size1,pOutPara1,puiOutPara1);
    
    printf("data length : %d\n",puiOutPara1[0]);
    printf("Return parameter information:");
        for (int i = 0; i < puiOutPara1[0]; i++) {
            printf("%02X ", pOutPara1[i]);
        }

    //打印获取鉴权请求返回参数
    PWL_GetSTAAuthReq(AuthReqSta,actual_size2,pOutPara2,puiOutPara2);
    printf("data length : %d\n",puiOutPara2[0]);
    printf("Return parameter information:");
        for (int i = 0; i < puiOutPara2[0]; i++) {
            printf("%02X ", pOutPara2[i]);
        }

            //打印获取鉴权响应返回参数
    PWL_GetAPAuthRes(AuthResAp,actual_size3,pOutPara3,puiOutPara3);
    printf("data length : %d\n",puiOutPara3[0]);
    printf("Return parameter information:");
        for (int i = 0; i < puiOutPara3[0]; i++) {
            printf("%02X ", pOutPara3[i]);
        }

            //打印获取鉴权响应返回参数
    PWL_GetSTAAuthConf(AuthConfSta,actual_size4,pOutPara4,puiOutPara4);
    printf("data length : %d\n",puiOutPara4[0]);
    printf("Return parameter information:");
        for (int i = 0; i < puiOutPara4[0]; i++) {
            printf("%02X ", pOutPara4[i]);
        }
	  printf("Hello World !\n");
  	return 0;
}
