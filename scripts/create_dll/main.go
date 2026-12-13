package main

import (
	"log"
	"os"
	"os/exec"
	"path"
	"strconv"
	"strings"
	"time"

	"github.com/joho/godotenv"
)

func main() {
	godotenv.Load("./.env")
	command := exec.Command("cmake", "--build", "build", "--config", "Game__Shipping__Win64")
	command.Stdout = os.Stdout
	command.Stderr = os.Stderr
	err := command.Run()
	if err != nil {
		log.Println(err)
	}
	os.MkdirAll(os.Getenv("DWMAPI_DLL_PATH"), 0755)
	os.MkdirAll(os.Getenv("MAIN_DLL_PATH"), 0755)
	os.Remove(os.Getenv("DWMAPI_DLL_PATH"))
	os.CopyFS(os.Getenv("DWMAPI_DLL_PATH"), os.DirFS(os.Getenv("BUILT_DWMAPI_PATH")))
	backup_previous_mod()
	os.CopyFS(os.Getenv("MAIN_DLL_PATH"), os.DirFS(os.Getenv("BUILT_MAIN_DLL_PATH")))
}

func backup_previous_mod() {
	dir, _ := path.Split(os.Getenv("MAIN_DLL_PATH"))
	now := time.Now()
	formatted_now := []string{strconv.Itoa(now.Year()), strconv.Itoa(int(now.Month())), strconv.Itoa(now.Day()), strconv.Itoa(now.Hour()), strconv.Itoa(now.Minute()), strconv.Itoa(now.Second())}
	formatted_name := "main_" + strings.Join(formatted_now, "_")
	new_dir := strings.Replace(dir, "dlls", "backups", -1)
	err := os.CopyFS(new_dir+formatted_name, os.DirFS(os.Getenv("MAIN_DLL_PATH")))
	if err != nil {
		log.Fatalln(err)
	}
	os.Remove(os.Getenv("MAIN_DLL_PATH"))
}
