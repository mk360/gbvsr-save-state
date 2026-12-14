package main

import (
	"archive/zip"
	"io"
	"os"

	"github.com/joho/godotenv"
)

func main() {
	godotenv.Load("./.env")
	archive, _ := os.Create("release.zip")
	defer archive.Close()
	zip_writer := zip.NewWriter(archive)
	main_dll, _ := os.Open(os.Getenv("BUILT_MAIN_DLL_PATH"))
	dwmapi, _ := os.Open(os.Getenv("BUILT_DWMAPI_PATH"))
	ue4ss_dll, _ := os.Open(os.Getenv("UE4SS_DLL_PATH"))
	written_main_dll, _ := zip_writer.Create("Mods/TonionsSaveStateMod/dlls/main.dll")

	io.Copy(written_main_dll, main_dll)
	written_dwmapi, _ := zip_writer.Create("dwmapi.dll")
	io.Copy(written_dwmapi, dwmapi)
	written_ue4ss_dll, _ := zip_writer.Create("UE4SS.dll")
	io.Copy(written_ue4ss_dll, ue4ss_dll)
	zip_writer.Create("Mods/TonionsSaveStateMod/enabled.txt")
	defer main_dll.Close()
	defer dwmapi.Close()
	defer ue4ss_dll.Close()
	zip_writer.Close()
}
