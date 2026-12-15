@echo off
rem The merge train's copy of the integrated tree (D:\DNI_int) into the build copy (D:\DNI_train). Only changed files are copied.
robocopy D:\DNI_int\Source D:\DNI_train\Source /MIR /NFL /NDL /NJH /NJS /NP
robocopy D:\DNI_int\Config D:\DNI_train\Config /MIR /NFL /NDL /NJH /NJS /NP
copy /Y D:\DNI_int\DaylightNotIncluded.uproject D:\DNI_train\ >nul
exit /b 0
