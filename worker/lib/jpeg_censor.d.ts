declare function jpeg_censor(opts: object): Promise<{
  censor(bytes: Uint8Array, regions: Float64Array, orientation: number): {
    error?: string;
    data: Uint8Array;
    readMs: number;
    workMs: number;
    writeMs: number;
  };
}>;
export default jpeg_censor;
