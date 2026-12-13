import type { IStorageFile } from 'vuesp-components/storage';
import type { IStorageAdapter, IStorageBrowserApi, IStorageLoadHandlers } from '@/types/storage';

import { computed, ref, watch } from 'vue';
import { useFetch } from '@vueuse/core';
import { createDownloadLink } from 'vuesp-components/helpers';

import { useConnection } from '@/composables/useConnection';
import { useLocale } from '@/composables/useLocale';
import { KEY } from '@/generated/protocol';

import { dirPath, filePath } from './paths';
import { buildUpload } from './upload';

interface ISdInfo {
  state?: boolean;
  ready?: boolean;
  total?: number;
  used?: number;
}

// ESP32-CAM keeps the card mounted through SD_MMC. The adapter reads state
// from /sd/info so the shared Device protocol does not need extra fields.
export const createSdAdapter = (): IStorageAdapter => {
  const { $t } = useLocale();
  const { main, isInit, onSend } = useConnection((send) => send(KEY.DEVICE));

  const ready = ref(false);
  const total = ref(0);
  const used = ref(0);

  const canUse = computed(() => ready.value);
  const disabledMessage = computed(() => $t('sd.removed'));

  const info = async () => {
    const { data } = await useFetch('/sd/info', { cache: 'no-store' }).get().json();
    const value = data.value as ISdInfo | null;
    ready.value = Boolean(value?.state && value.ready);
    total.value = value?.total ?? 0;
    used.value = value?.used ?? 0;
    return ready.value;
  };

  const guard = async (): Promise<boolean> => info();

  const load = async (path: string[], handlers: IStorageLoadHandlers): Promise<void> => {
    await info();
    if (!ready.value) return;

    const { data } = await useFetch(`/sd/list?path=${encodeURIComponent(dirPath(path))}`, {
      cache: 'no-store',
    })
      .get()
      .json();
    if (!Array.isArray(data.value)) return;

    for (const item of data.value as IStorageFile[]) {
      handlers.onFile({
        name: item.name,
        size: item.size,
        isDir: Boolean(item.isDir),
        isFile: Boolean(item.isFile),
      });
    }
  };

  const upload = async (path: string[], list: FileList): Promise<IStorageFile[] | null> => {
    if (!(await guard())) return null;

    const { body, files } = buildUpload(path, list);
    const { data } = await useFetch('/sd', { body }).post().json();
    if (!data.value?.state) return null;

    await info();
    return files;
  };

  const createFolder = async (path: string[], name: string): Promise<boolean> => {
    if (!(await guard())) return false;

    const full = `${dirPath(path)}${name}`;
    const { data } = await useFetch(`/sd/mkdir?path=${encodeURIComponent(full)}`).post().json();
    if (!data.value?.state) return false;

    await info();
    return true;
  };

  const move = async (from: string, to: string): Promise<boolean> => {
    if (!(await guard())) return false;

    const { data } = await useFetch(
      `/sd/rename?from=${encodeURIComponent(from)}&to=${encodeURIComponent(to)}`,
    )
      .post()
      .json();
    if (!data.value?.state) return false;

    await info();
    return true;
  };

  const remove = async (path: string[], file: IStorageFile): Promise<boolean> => {
    if (!(await guard())) return false;

    const suffix = file.isDir ? '&recursive=1' : '';
    const { data } = await useFetch(`/sd?file=${encodeURIComponent(filePath(path, file))}${suffix}`)
      .delete()
      .json();
    if (!data.value?.state) return false;

    await info();
    return true;
  };

  const format = async (): Promise<boolean> => false;

  const download = (path: string[], file: IStorageFile) => {
    createDownloadLink(`/sd?file=${encodeURIComponent(filePath(path, file))}`, file.name);
  };

  return {
    source: 'sd',
    root: 'SD',
    title: computed(() => $t('sd.title')),
    emptyText: computed(() => $t('storage.empty')),
    formatConfirm: 'format',
    canUse,
    canFormat: computed(() => false),
    used: computed(() => used.value),
    total: computed(() => total.value),
    disabledMessage,
    dirPath,
    filePath,
    load,
    upload,
    createFolder,
    move,
    remove,
    format,
    download,
    confirmRemove: (_path, file) => (file.isDir ? 'storage.deleteDir' : 'sd.delete'),
    init(api: IStorageBrowserApi) {
      onSend(KEY.DEVICE);
      const deviceReady = computed(() => Boolean(main.value.device.sdReady));
      watch(
        [isInit, deviceReady],
        ([initialized, available]) => {
          if (!initialized) return;
          if (available) void api.refresh();
          else api.reset();
        },
        { immediate: true },
      );
    },
  };
};
