#ifndef _LIB_IOCTRL_H
#define _LIB_IOCTRL_H

typedef enum {
	ITX19D,
	ITX40D,
	ITX37U,
	ITX45U,
	ITX67U,
	ITX108U,
	R194,
	EPIC45P,
	NUC42D,
	RUT40R,
	ITX54U,
	ITX86YS,
	ITXTL68,
	EPIC19P,
	K900,
	NUC54D,
	YCJ6412,
	NUC18D,
	NUC19D,
	ITX810U,
	EPIC40P,
	YCH2L6C,//YC-HASWELL-2L6C
	VB5330,
	GK0045,
	ITX60D,
	NUC62R,
	CWX86P4,
	ITX86M,
	EPIC54P,
	MN0045,
	NUC42R,
	EPIC37P,
	GYPAD19,
	PPC4500,
	ITX310D,
	ITX310P,
	ITX110U,
}PROJECT_IDENT;

typedef enum{
	JGPIO_PIN3,
	JGPIO_PIN4,
	JGPIO_PIN5,
	JGPIO_PIN6,
	JGPIO_PIN7,
	JGPIO_PIN8,
	JGPIO_PIN9,
	JGPIO_PIN10,
	JGPIO_ALLPIN,
}GPIO_INDEX;

typedef enum {
	WDT_TIMER_SECOND,
	WDT_TIMER_MINUTE,
}WDT_TIMER_MODE;

typedef enum {
	DR_OUPUT,
	DR_INPUT,
}GPIO_DERECTION_STATE;

/*
**函数：libIoPortInit
**函数说明:初始化驱动
**参数：hlib 模块地址指针
**      ProjectIdent 主板识别号
**      Reserved 保留，未使用，     
**返回值: 0 成功，非0失败 ，成功时并导出HMODULE的实例hlib
*/
extern "C" __declspec(dllexport) int libIoPortInit(HMODULE* hlib, PROJECT_IDENT ProjectIdent, unsigned char Reserved);

/*
**函数：SetGpioPinDerection
**函数说明:设置管脚输入输出功能
**参数：hlib 模块地址指针，index 管脚序号（参看GPIO_INDEX枚举定义），state 管脚功能（参看GPIO_DERECTION_STATE枚举定义）,DR_INPUT为输入，DR_OUPUT为输出
**返回值: 0 成功，非0失败
*/
extern "C" __declspec(dllexport) int SetGpioPinDerection(const HMODULE *hlib, GPIO_INDEX index, GPIO_DERECTION_STATE state);


/*
**函数：GetPinLevel
**函数说明:获取管脚的输入输出状态
**参数：hlib 模块地址指针，index 管脚序号（参看GPIO_INDEX枚举定义），state 导出管脚输入状态,0为低电平，1为高电平
**返回值: 0 成功，非0失败
*/
extern "C" __declspec(dllexport) int GetGpioPinLevel(const HMODULE* hlib, GPIO_INDEX index, unsigned char* state);


/*
**函数：SetPinLevel
**函数说明:设置管脚的输入输出状态
**参数：hlib 模块地址指针，index GPIO序号，state 设置管脚输出状态,0为低电平，1为高电平
**返回值: 0 成功，非0失败
*/
extern "C" __declspec(dllexport) int SetGpioPinLevel(const HMODULE* hlib, GPIO_INDEX index, unsigned char state);


extern "C" __declspec(dllexport) int OpenWatchdogTimer(const HMODULE *hlib, unsigned char *timerCounter);

extern "C" __declspec(dllexport) int ModWatchdogTimer(const HMODULE *hlib, WDT_TIMER_MODE TimerMode, unsigned char TimerCounter);

extern "C" __declspec(dllexport) int WatchdogTimerKeepAlive(const HMODULE *hlib);

extern "C" __declspec(dllexport) int CloseWatchdogTimer(const HMODULE *hlib);


/*
**函数：libIoPortDeinit
**函数说明:卸载驱动及导入SDK动态库
**参数：hlib 模块地址指针
**返回值: 0 成功，非0失败
*/
extern "C" __declspec(dllexport) int libIoPortDeinit(HMODULE* hlib);

#endif