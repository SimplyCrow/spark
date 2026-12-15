#include "file.h"

#include <efi.h>
#include <efilib.h>

static bool load_file_handle(char16 *path, EFI_FILE_HANDLE *handle)
{
        EFI_LOADED_IMAGE_PROTOCOL *loaded_image = NULL;
        EFI_FILE_HANDLE root;
        EFI_STATUS status;

        status = uw(BS->HandleProtocol, 3, GLOBAL_IMAGE_HANDLE, &gEfiLoadedImageProtocolGuid, (void **)&loaded_image);
        if(EFI_ERROR(status)) {
                Print(u"ERROR: Could not find image protocol\n");
                return false;
        }

        root = LibOpenRoot(loaded_image->DeviceHandle);
        if(!root) {
                Print(u"ERROR: Could not open root\n");
                return false;
        }

        status = uw(root->Open, 5,
                        root, handle, path,
                        EFI_FILE_MODE_READ,
                        EFI_FILE_READ_ONLY
                        | EFI_FILE_HIDDEN
                        | EFI_FILE_SYSTEM);
        if(EFI_ERROR(status)) {
                Print(u"ERROR: Could not open file: %s\n", path);
                return false;
        }

        uw(root->Close, 1, root);
        return true;

}

static bool get_file_size(EFI_FILE_HANDLE file_handle, size_t *file_size)
{
        EFI_FILE_INFO *file_info = LibFileInfo(file_handle);
        if(!file_info) {
                Print(u"ERROR: Could not get file info\n");
                return false;
        }

        UINT64 size = file_info->FileSize;
        *file_size = size;

        FreePool(file_info);
        return true;
}

bool load_file(char16 *path, struct file_t *file)
{
        if(!file) {
                Print(u"ERROR: NULL file_t pointer\n");
                return false;
        }

        EFI_FILE_HANDLE handle;
        if(!load_file_handle(path, &handle)) {
                return false;
        }

        size_t file_size = 0;
        if(!get_file_size(handle, &file_size)) {
                uw(handle->Close, 1, handle);
                return false;
        }

        file->size = file_size;
        file->buffer = AllocatePool(file->size);
        if(!file->buffer) {
                Print(u"ERROR: Could not allocate file buffer of size %lu\n", file->size);
                uw(handle->Close, 1, handle);
                return false;
        }

        EFI_STATUS status = uw(handle->Read, 3, handle, &file->size, file->buffer);
        if(EFI_ERROR(status)) {
                Print(u"ERROR: Could not read file: %s\n", path);
                uw(handle->Close, 1, handle);
                return false;
        }

        uw(handle->Close, 1, handle);

        Print(u"Loaded file: %s\n", path);

        return true;

}
