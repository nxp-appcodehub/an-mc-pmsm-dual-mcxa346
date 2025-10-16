# NXP Application Code Hub
[<img src="https://mcuxpresso.nxp.com/static/icon/nxp-logo-color.svg" width="100"/>](https://www.nxp.com)

## AN14717: Dual PMSM FOC on MCX A
This application note describes the implementation of sensorless dual motor FOC on NXP MCXA346 MCUs. Please refer to [AN14717](https://www.nxp.com/webapp/Download?colCode=AN14717&isHTMLorPDF=HTML) for complete instructions on how to use this software.  
This application note mainly introduces the principle of one shunt PMSM FOC, hardware and software implementation with NXP development kit, including a detailed peripheral setup,driver description and FreeMASTER operation guide.

#### Boards: FRDM-MCXA346
#### Categories: Motor Control
#### Peripherals: ADC, PWM
#### Toolchains: MCUXpresso IDE

## Table of Contents
1. [Software](#step1)
2. [Hardware](#step2)
3. [Setup](#step3)
4. [Results](#step4)
5. [FAQs](#step5) 
6. [Support](#step6)
7. [Release Notes](#step7)

## 1. Software<a name="step1"></a>
- Download and install [MCUXpresso IDE V25.03 or later](https://www.nxp.com/design/design-center/software/development-software/mcuxpresso-software-and-tools-/mcuxpresso-integrated-development-environment-ide:MCUXpresso-IDE).
- Download and install the latest version of [FreeMASTER](https://www.nxp.com/design/software/development-software/freemaster-run-time-debugging-tool:FREEMASTER)(3.2.2.2).
- Download the code from Git repository an-mc-pmsm-dual-mcxa346.  
- MCUXpresso for Visual Studio Code: This example supports MCUXpresso for Visual Studio Code, for more information about how to use Visual Studio Code please refer [here](https://www.nxp.com/design/training/getting-started-with-mcuxpresso-for-visual-studio-code:TIP-GETTING-STARTED-WITH-MCUXPRESSO-FOR-VS-CODE).

## 2. Hardware<a name="step2"></a>
- [FRDM-MCXA346 Development Board](https://www.nxp.com/design/design-center/development-boards-and-designs/FRDM-MCXA346?tab=Buy_Parametric_Tab#buy).
- 2 pcs [FRDM-MC-LVPMSM](https://www.nxp.com/design/development-boards/freedom-development-boards/mcu-boards/nxp-freedom-development-platform-for-low-voltage-3-phase-pmsm-motor-control:FRDM-MC-LVPMSM).
- 2 [LINIX 45ZWN24 motor](https://www.nxp.com/design/development-boards/freedom-development-boards/mcu-boards/low-voltage-3-phase-motor-for-frdm-platform:FRDM-MC-LVMTR).
- Personal Computer
- USB type-C cable and 24V adaptor.

## 3. Setup<a name="step3"></a>
### 3.1 Import project
#### 3.1.A Import project from Application Code Hub
1. Open MCUXpresso IDE, in the Quick Start Panel, choose **Import from Application Code Hub** 
2. Found demo you need by searching the name directly or selecting tags you interested in. Open the project, click the **GitHub link** to then **Next**. 
3. Select **main** branch and then click **Next**.
4. Select your local path for the repo in **Destination->Directory:** window. The MCUXpresso IDE will clone the repo to the path that your selected, **Next** after the clone process.
5. Select **Import existing Eclipse projects** in **Wizard for project import** window then **Next**. 
6. Select the project in this repo(only one project in this repo) then **Finish**. 
#### 3.1.B Import project after clone git repo to your local path
1. Clone repo **an-mc-pmsm-dual-mcxa346** <!--[an-mc-pmsm-dual-mcxa346](https://github.com/nxp-appcodehub/aan-mc-pmsm-dual-mcxa346/browse)-->from **GitHub**. Open MCUXpresso IDE, in the Quick Start Panel, choose **Import project(s) from file system** .
2. Select your local path of the repo in **Project directory(unpacked)** item then **Next**. If you download a compressed pack from GitHub, Select your local path of the package in **Project archive(zip)** item.
3. Select the project in this repo(show in **Projects:** window, only one project in this repo), then **Finish**. . The project will be pasted to your IDE workspace if you click **Copy projects into workspace** in **Options** item, the change you made will be saved in the copy in workspace.
#### 3.1.2 Then you will see the project in **Project Explorer** window.
### 3.2 Compiler the project

This project contains 3 configurations, **Debug**, **Release** and **Release_sramx**. **Release_SRAMX** configuration has a standalone link script to allocate frequently called code in SRAMX to improve performance. **Reight click** the project name in **Project Explorer** window, and select **Properties** to open properties window. Open **Manage Configurations**, select configuration you want to use then **Set Active**.  
The symbol **RTCESL_MAU_ON** defined in preprocessor is used to control the MAU function. If **RTCESL_MAU_ON** is defined and equal to 1, the **sin** and **cos** function used in PARK transformation and **atan** function used in BEMF observor will be calcualted by MAU.  
Use build botton in toolbar to compiler the project.  

### 3.3 Hardware setup
#### 3.3.1 Connect the motor and power shield board.
 Connect the 3-phase wire of the **frist motor(M1)** to the **J7** connector on the **first FRDM-MC-LVPMSM** according to phase sequence (**White** wide--phase**A**; **Bule** wide--phase**B**; **Green** wide--phase**C**). Repeat the same steps for the **second motor(M2)** and **second FRDM-MC-LVPMSM**.

#### 3.3.2A Combine the motor kit with adaptor board.
Connect the **first FRDM-MC-LVPMSM** board to the **J1_M1~J4_M1** arduino connector of the **NXP Dual Motor Adaptor Board**. And connect the **second FRDM-MC-LVPMSM** board to the **J1_M2~J4_M2** arduino connector of the adaptor board. The **FRDM-MCXA346** board is connected to the **J1_FRDM1~J4_FRDM1** arduino connector at the bottom of the adaptor board. 
The GERBER file and schematic of the adaptor are in path **"an-mc-pmsm-dual-mcxa346\dual_motor_adapter_board"**.

#### 3.3.2B Combine the motor kit with fly wire.
Connect the **first FRDM-MC-LVPMSM** board to the **J1~J4** arduino connector of the **FRDM-MCXA346**. And connect the **second FRDM-MC-LVPMSM** board to the **first FRDM-MC-LVPMSM** with wire according according to the following rules:  

|M1|z|M2|function||M1|z|M2|function|
|:----|:----:|:----|:----:|:----:|:----|:----:|:----|:----:|
|J2-11| --> |J2-1|CUR_A| |J1-7| --> |J3-15| PWM_AT |
|J2-13| --> |J2-3|CUR_B| |J1-5| --> |J3-13| PWM_AB |
|J2-15| --> |J2-5|CUR_C| |J1-11| --> |J3-11| PWM_BT |
|J2-17| --> |J2-7|VOLT_BUS | |J1-9| --> |J3-9| PWM_BB |
|J2-19| --> |J2-9|CUR_BUS | |J1-15| --> |J3-7| PWM_CT |
|J3-14| --> |J3-14|GND| |J1-13| --> |J3-5| PWM_CB |
|J3-4| --> |J3-4| P3V3| |  |   |   |   |

#### 3.3.3 
Power the FRDM-MC-LVPMSM board with 24V adaptor.  
Use a USB cable to connect to the FRDM board via **J15** connector. Download the code using debug button in tool bar after compiler. Select **CMSIS-DAP** or **J-Link** in **Debug As** according firmware in your on-board debugger. 

### 3.4 Run the demo
Press **SW3** on **FRDM-MCXA346** to control the **motor M1** to run or stop, **SW3** for **motor M2**. Or use FreeMASTER project **"pmsm_float.pmpx"** in the package path **"an-mc-pmsm-dual-mcxa346\motor_control\freemaster"** to control the motor, change rotor speed and obverse the speed or other value.  **"pmsm_float_release.pmpx"** is used for the **Release** configuration. **"pmsm_float_release_sramx.pmpx"** is used for the **Release_sramx** configuration.

## 4. Results<a name="step4"></a>
Here are CPU loading performance of the demo(not enable MAU):  

||Debug - Configuration|Release - Configuration|Release_sramx - Configuration|
|:----|:----:|:----:|:----:|
|Fast loop interval|62.5us(16kHz)|62.5us(16kHz)|62.5us(16kHz)|
|Fast loop processing time for M1 |13.0us |13.2us | 7.5us |
|Fast loop loading for M1|20.7% |21.1% |12.0% |
|Fast loop processing time for M2 |12.9us |13.2us |7.5us |
|Fast loop loading for M2|20.7% |21.1% |12.0% |
|Slow loop interval|1ms(1kHz)|1ms(1kHz)|1ms(1kHz)|
|Slow loop processing time for M1|1.7us |1.7us |1.1us |
|Slow loop loading for M1 |0.17% |0.17% |0.11% |
|Slow loop processing time for M2|1.7us |1.7us |1.1us |
|Slow loop loading for M2 |0.17% |0.17% |0.11% |
|Total CPU loading|41.7% |42.6% |24.3% |
  
Here are CPU loading performance of the demo(enable MAU):  

||Debug - Configuration|Release - Configuration|Release_sramx - Configuration|
|:----|:----:|:----:|:----:|
|Fast loop interval|62.5us(16kHz)|62.5us(16kHz)|62.5us(16kHz)|
|Fast loop processing time for M1 |11.0us |11.2us | 6.5us |
|Fast loop loading for M1|17.7% |17.7% |10.4% |
|Fast loop processing time for M2 |10.8us |11.1us |6.5us |
|Fast loop loading for M2|17.3% |17.8% |10.4% |
|Slow loop interval|1ms(1kHz)|1ms(1kHz)|1ms(1kHz)|
|Slow loop processing time for M1|1.8us |1.6us |1.1us |
|Slow loop loading for M1 |0.18% |0.16% |0.11% |
|Slow loop processing time for M2 |1.8us |1.7us |1.1us |
|Slow loop loading for M2 |0.18% |0.17% |0.11% |
|Total CPU loading |35.3% |35.8% |21.0% |

## 5. FAQs<a name="step5"></a>
*Include FAQs here if appropriate. If there are none, then remove this section.*

## 6. Support<a name="step6"></a>
*Provide URLs for help here.*

#### Project Metadata

<!----- Boards ----->
[![Board badge](https://img.shields.io/badge/Board-FRDM&ndash;MCXA346-blue)]()

<!----- Categories ----->
[![Category badge](https://img.shields.io/badge/Category-MOTOR%20CONTROL-yellowgreen)](https://mcuxpresso.nxp.com/appcodehub?category=motor_control)

<!----- Peripherals ----->
[![Peripheral badge](https://img.shields.io/badge/Peripheral-ADC-yellow)](https://mcuxpresso.nxp.com/appcodehub?peripheral=adc)
[![Peripheral badge](https://img.shields.io/badge/Peripheral-PWM-yellow)](https://mcuxpresso.nxp.com/appcodehub?peripheral=pwm)

<!----- Toolchains ----->
[![Toolchain badge](https://img.shields.io/badge/Toolchain-MCUXPRESSO%20IDE-orange)](https://mcuxpresso.nxp.com/appcodehub?toolchain=mcux)

Questions regarding the content/correctness of this example can be entered as Issues within this GitHub repository.

>**Warning**: For more general technical questions regarding NXP Microcontrollers and the difference in expected functionality, enter your questions on the [NXP Community Forum](https://community.nxp.com/)

[![Follow us on Youtube](https://img.shields.io/badge/Youtube-Follow%20us%20on%20Youtube-red.svg)](https://www.youtube.com/NXP_Semiconductors)
[![Follow us on LinkedIn](https://img.shields.io/badge/LinkedIn-Follow%20us%20on%20LinkedIn-blue.svg)](https://www.linkedin.com/company/nxp-semiconductors)
[![Follow us on Facebook](https://img.shields.io/badge/Facebook-Follow%20us%20on%20Facebook-blue.svg)](https://www.facebook.com/nxpsemi/)
[![Follow us on Twitter](https://img.shields.io/badge/X-Follow%20us%20on%20X-black.svg)](https://x.com/NXP)

## 7. Release Notes<a name="step7"></a>
| Version | Description / Update                           | Date                        |
|:-------:|------------------------------------------------|----------------------------:|
| 1.0     | Initial release on Application Code Hub        | October 17<sup>st</sup> 2025 |
